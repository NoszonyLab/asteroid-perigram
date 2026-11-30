// SPDX-License-Identifier: GPL-3.0-or-later
#include "service.h"

#include <QDBusConnection>
#include <QDBusPendingCall>
#include <QDBusReply>
#include <QDBusServer>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>

static QJsonObject json(const QByteArray &text)
{
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(text, &error);
    if (error.error != QJsonParseError::NoError)
        qFatal("%s in %s", qPrintable(error.errorString()), text.constData());
    return document.object();
}

static QJsonObject newChat(qint64 id, bool channel = false)
{
    return json(QString(R"({"@type":"updateNewChat","chat":{"id":%1,"title":"Chat",
        "type":{"@type":"chatTypeSupergroup","supergroup_id":1,"is_channel":%2},
        "positions":[{"list":{"@type":"chatListMain"},"order":"5"}]}})")
        .arg(id).arg(channel ? "true" : "false").toUtf8());
}

static QJsonObject message(qint64 chat, qint64 id)
{
    return {{"id", id}, {"chat_id", chat}, {"content", QJsonObject{{"@type", "messageText"}}}};
}

// Messages from `first` down.
static QJsonObject history(qint64 first, int count)
{
    QJsonArray messages;
    for (int i = 0; i < count; i++)
        messages.append(message(1, first - i));
    return {{"@type", "messages"}, {"messages", messages}};
}

static const QJsonObject Failure{{"@type", "error"}, {"code", 400}, {"message", "It failed"}};
static const QJsonObject Ok{{"@type", "ok"}};

class FakeTelegram : public Telegram
{
public:
    void start() override { }
    void send(QJsonObject request, Answer answer) override { m_requests.append({request, answer}); }

    int count(const QString &type) const
    {
        int found = 0;
        for (const auto &request : m_requests)
            found += request.first["@type"].toString() == type;
        return found;
    }

    // Removes the first request of the type and returns what to answer it with.
    Answer take(const QString &type, QJsonObject *request = nullptr)
    {
        for (int i = 0; i < m_requests.size(); i++) {
            if (m_requests[i].first["@type"].toString() != type)
                continue;
            const auto found = m_requests.takeAt(i);
            if (request)
                *request = found.first;
            return found.second;
        }
        qFatal("no request %s", qPrintable(type));
        return {};
    }

    void clear() { m_requests.clear(); }

private:
    QList<QPair<QJsonObject, Answer>> m_requests;
};

class ClockedService : public Service
{
public:
    using Service::Service;

    // In seconds.
    void pass(int awake, int asleep = 0)
    {
        m_awake += awake;
        m_asleep += asleep;
    }

protected:
    qint64 now(clockid_t clock) const override
    {
        return (m_awake + (clock == CLOCK_BOOTTIME ? m_asleep : 0)) * 1000;
    }

private:
    qint64 m_awake = 1000;
    qint64 m_asleep = 1000;
};

class ServiceTest : public QObject
{
    Q_OBJECT

    std::unique_ptr<FakeTelegram> m_telegram;
    std::unique_ptr<ClockedService> m_service;
    std::unique_ptr<QDBusServer> m_server;
    std::unique_ptr<QDBusConnection> m_client;
    int m_number = 0;

    void ready()
    {
        emit m_telegram->updated(json(R"({"@type":"updateAuthorizationState",
            "authorization_state":{"@type":"authorizationStateReady"}})"));
    }

    void known(qint64 chat) { emit m_telegram->updated(newChat(chat)); }

    QDBusPendingCall call(const QString &method, const QVariantList &arguments = {})
    {
        auto message = QDBusMessage::createMethodCall({}, "/", "org.asteroidos.Perigram1", method);
        message.setArguments(arguments);
        return m_client->asyncCall(message);
    }

    QJsonObject messages() { return json(m_service->Messages().toUtf8()); }

    QTimer *timer(int interval)
    {
        for (QTimer *timer : m_service->findChildren<QTimer *>())
            if (timer->interval() == interval)
                return timer;
        return nullptr;
    }

    // As if the time had come.
    void fire(int interval)
    {
        QTimer *due = timer(interval);
        if (due->isSingleShot())
            due->stop();
        QMetaObject::invokeMethod(due, "timeout");
    }

private slots:
    void init()
    {
        m_telegram = std::make_unique<FakeTelegram>();
        m_service = std::make_unique<ClockedService>(*m_telegram);
        m_service->start();

        // A bus of its own, so that the answers are the real ones.
        m_server = std::make_unique<QDBusServer>("unix:tmpdir=/tmp");
        m_server->setAnonymousAuthenticationAllowed(true);
        bool connected = false;
        connect(m_server.get(), &QDBusServer::newConnection, this, [&](QDBusConnection bus) {
            connected = bus.registerObject("/", m_service.get(), QDBusConnection::ExportScriptableSlots);
        });
        m_client = std::make_unique<QDBusConnection>(
            QDBusConnection::connectToPeer(m_server->address(), QString("client%1").arg(++m_number)));
        QTRY_VERIFY(connected);
    }

    void cleanup()
    {
        QDBusConnection::disconnectFromPeer(QString("client%1").arg(m_number));
        m_client.reset();
        m_server.reset();
        m_service.reset();
        m_telegram.reset();
    }

    void opensAChatThatIsNotLoaded()
    {
        ready();
        auto open = call("Open", {"1"});
        QTRY_COMPARE(m_telegram->count("getChat"), 1);
        QVERIFY(!open.isFinished());
        QJsonObject request;
        const auto answer = m_telegram->take("getChat", &request);
        QCOMPARE(request["chat_id"].toInt(), 1);
        known(1);
        answer({{"@type", "chat"}, {"id", 1}});
        QTRY_VERIFY(open.isFinished());
        QVERIFY(!open.isError());
        QCOMPARE(m_telegram->count("openChat"), 1);
        QCOMPARE(m_telegram->count("getChatHistory"), 1);
        QCOMPARE(messages()["chat"].toString(), "1");
    }

    void doesNotOpenAChannel()
    {
        ready();
        auto open = call("Open", {"1"});
        auto send = call("Send", {"1", "hi", ""});
        QTRY_COMPARE(m_telegram->count("getChat"), 2);
        const auto first = m_telegram->take("getChat"), second = m_telegram->take("getChat");
        emit m_telegram->updated(newChat(1, true));
        first({{"@type", "chat"}, {"id", 1}});
        second({{"@type", "chat"}, {"id", 1}});
        QTRY_VERIFY(open.isFinished() && send.isFinished());
        QVERIFY(open.isError() && send.isError());
        QCOMPARE(m_telegram->count("openChat"), 0);
        QCOMPARE(m_telegram->count("sendMessage"), 0);
    }

    void tellsWhyAChatDidNotLoad()
    {
        ready();
        auto open = call("Open", {"1"});
        QTRY_COMPARE(m_telegram->count("getChat"), 1);
        m_telegram->take("getChat")(Failure);
        QTRY_VERIFY(open.isFinished());
        QCOMPARE(open.error().message(), "It failed");
    }

    void refusesToOpenBeforeTheSignIn()
    {
        auto open = call("Open", {"1"});
        QTRY_VERIFY(open.isFinished());
        QVERIFY(open.isError());
        QCOMPARE(m_telegram->count("getChat"), 0);
    }

    void aChatThatLoadsLateDoesNotReplaceAnother()
    {
        ready();
        known(2);
        auto open = call("Open", {"1"});
        QTRY_COMPARE(m_telegram->count("getChat"), 1);
        m_service->Open("2");
        known(1);
        m_telegram->take("getChat")({{"@type", "chat"}, {"id", 1}});
        QTRY_VERIFY(open.isFinished());
        QVERIFY(open.isError());
        QCOMPARE(messages()["chat"].toString(), "2");
    }

    void sendsToAChatThatIsNotLoaded()
    {
        ready();
        auto send = call("Send", {"1", " hi ", "7"});
        QTRY_COMPARE(m_telegram->count("getChat"), 1);
        known(1);
        m_telegram->take("getChat")({{"@type", "chat"}, {"id", 1}});
        QJsonObject request;
        const auto answer = m_telegram->take("sendMessage", &request);
        QCOMPARE(request["chat_id"].toInt(), 1);
        QCOMPARE(request["reply_to"].toObject()["message_id"].toInt(), 7);
        QTest::qWait(50);
        QVERIFY(!send.isFinished());
        answer(Ok);
        QTRY_VERIFY(send.isFinished());
        QVERIFY(!send.isError());
    }

    void seenIsOfTheOpenChatOnly()
    {
        ready();
        known(1);
        m_service->Open("1");
        m_telegram->take("getChatHistory")(history(100, 20));
        m_service->Seen("2", "100");
        QCOMPARE(m_telegram->count("viewMessages"), 0);
        m_service->Seen("1", "100");
        QCOMPARE(m_telegram->count("viewMessages"), 1);
    }

    void leavesWhenIdle()
    {
        ready();
        QSignalSpy leaving(m_service.get(), &Service::leaving), finished(m_service.get(), &Service::finished);
        // The name must be gone before the database closes.
        connect(m_service.get(), &Service::leaving, this, [this] { QCOMPARE(m_telegram->count("close"), 0); });
        m_service->pass(100);
        fire(10000);
        QCOMPARE(leaving.size(), 0);
        fire(3000);
        QCOMPARE(leaving.size(), 1);
        QCOMPARE(m_telegram->count("close"), 1);
        QCOMPARE(finished.size(), 0);
        emit m_telegram->updated(json(R"({"@type":"updateAuthorizationState",
            "authorization_state":{"@type":"authorizationStateClosed"}})"));
        QCOMPARE(finished.size(), 1);
    }

    void aCallJustBeforeLeavingKeepsIt()
    {
        ready();
        QSignalSpy leaving(m_service.get(), &Service::leaving);
        m_service->pass(100);
        fire(10000);
        QVERIFY(timer(3000)->isActive());
        m_service->GetState();
        QVERIFY(!timer(3000)->isActive());
        fire(3000);
        QCOMPARE(leaving.size(), 0);
    }

    void givesTheAppTimeAfterASleep()
    {
        ready();
        QSignalSpy leaving(m_service.get(), &Service::leaving);
        m_service->pass(100);
        fire(10000);
        m_service->pass(0, 600);
        fire(3000);
        QCOMPARE(leaving.size(), 0);
        QVERIFY(timer(3000)->isActive());
        m_service->pass(3);
        fire(3000);
        QCOMPARE(leaving.size(), 1);
    }

    void refusesCallsWhileStopping()
    {
        ready();
        known(1);
        m_service->stop();
        m_telegram->clear();
        for (const auto &[method, arguments] : QList<QPair<QString, QVariantList>>{
                 {"GetState", {}}, {"Chats", {}}, {"MoreChats", {}}, {"Open", {"1"}}, {"Messages", {}},
                 {"LoadOlder", {}}, {"Seen", {"1", "1"}}, {"Send", {"1", "hi", ""}}, {"SubmitPassword", {"x"}},
                 {"Retry", {}}, {"LogOut", {}}}) {
            auto refused = call(method, arguments);
            QTRY_VERIFY(refused.isFinished());
            QCOMPARE(refused.error().name(), "org.asteroidos.Perigram.Leaving");
        }
        QCOMPARE(m_telegram->count("sendMessage"), 0);
        QCOMPARE(m_telegram->count("setOption"), 0);
    }

    void knownMessagesAreNotTheEnd()
    {
        ready();
        known(1);
        m_service->Open("1");
        // An update brings the message that the history then starts with.
        emit m_telegram->updated({{"@type", "updateNewMessage"}, {"message", message(1, 100)}});
        m_telegram->take("getChatHistory")(history(100, 1));
        QVERIFY(!messages()["complete"].toBool());
        QJsonObject request;
        const auto answer = m_telegram->take("getChatHistory", &request);
        QCOMPARE(request["from_message_id"].toInt(), 100);
        answer(history(99, 20));
        QCOMPARE(messages()["messages"].toArray().size(), 21);
        QCOMPARE(m_telegram->count("getChatHistory"), 0);
        m_service->LoadOlder();
        m_telegram->take("getChatHistory")(history(0, 0));
        QVERIFY(messages()["complete"].toBool());
        m_service->LoadOlder();
        QCOMPARE(m_telegram->count("getChatHistory"), 0);
    }

    void ignoresAnAnswerToAnEarlierOpening()
    {
        ready();
        known(1);
        m_service->Open("1");
        const auto stale = m_telegram->take("getChatHistory");
        m_service->Close();
        m_service->Open("1");
        const auto fresh = m_telegram->take("getChatHistory");
        stale(history(0, 0));
        QVERIFY(messages()["loading"].toBool());
        QVERIFY(!messages()["complete"].toBool());
        stale(history(100, 20));
        QCOMPARE(messages()["messages"].toArray().size(), 0);
        fresh(history(100, 20));
        QCOMPARE(messages()["messages"].toArray().size(), 20);
        QVERIFY(!messages()["complete"].toBool());
    }

    void stopsAskingForTheSameMessages()
    {
        ready();
        known(1);
        m_service->Open("1");
        int asked = 0;
        for (; m_telegram->count("getChatHistory") && asked < 50; asked++)
            m_telegram->take("getChatHistory")(history(100, 1));
        QCOMPARE(asked, 4);
        QVERIFY(!messages()["loading"].toBool());
    }

    void tellsAnErrorOfTheHistory()
    {
        ready();
        known(1);
        m_service->Open("1");
        m_telegram->take("getChatHistory")(Failure);
        QCOMPARE(messages()["problem"].toString(), "It failed");
        QVERIFY(!messages()["complete"].toBool());
        QVERIFY(!messages()["loading"].toBool());
        m_service->Open("1");
        QCOMPARE(messages()["problem"].toString(), "");
        m_telegram->take("getChatHistory")(history(100, 20));
        QCOMPARE(messages()["messages"].toArray().size(), 20);
    }

    void tellsWhenAllChatsAreLoaded()
    {
        ready();
        m_telegram->take("loadChats")(Ok);
        QVERIFY(!json(m_service->Chats().toUtf8())["complete"].toBool());
        m_service->MoreChats();
        QVERIFY(json(m_service->Chats().toUtf8())["loading"].toBool());
        m_telegram->take("loadChats")({{"@type", "error"}, {"code", 404}});
        QVERIFY(json(m_service->Chats().toUtf8())["complete"].toBool());
        m_service->MoreChats();
        QCOMPARE(m_telegram->count("loadChats"), 0);
    }
};

QTEST_GUILESS_MAIN(ServiceTest)
#include "service_test.moc"
