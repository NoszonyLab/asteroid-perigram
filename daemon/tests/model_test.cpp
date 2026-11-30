// SPDX-License-Identifier: GPL-3.0-or-later
#include "model.h"

#include <QJsonDocument>
#include <QTest>

static QJsonObject json(const QByteArray &text)
{
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(text, &error);
    if (error.error != QJsonParseError::NoError)
        qFatal("%s in %s", qPrintable(error.errorString()), text.constData());
    return document.object();
}

static QJsonObject chat(qint64 id, const char *type, const char *order)
{
    return json(QString(R"({"@type":"updateNewChat","chat":{"id":%1,"title":"Chat %1","type":%2,
        "unread_count":2,"last_read_inbox_message_id":10,"last_read_outbox_message_id":20,
        "positions":[{"list":{"@type":"chatListMain"},"order":"%3"}]}})").arg(id).arg(type, order).toUtf8());
}

static QJsonObject text(qint64 chat, qint64 id, bool out, const char *text = "hi")
{
    return json(QString(R"({"id":%1,"chat_id":%2,"is_outgoing":%3,"date":5,
        "sender_id":{"@type":"messageSenderUser","user_id":7},
        "content":{"@type":"messageText","text":{"text":"%4"}}})")
        .arg(id).arg(chat).arg(out ? "true" : "false", text).toUtf8());
}

static const char *Private = R"({"@type":"chatTypePrivate","user_id":7})";
static const char *Group = R"({"@type":"chatTypeSupergroup","supergroup_id":1,"is_channel":false})";
static const char *Channel = R"({"@type":"chatTypeSupergroup","supergroup_id":2,"is_channel":true})";

class ModelTest : public QObject
{
    Q_OBJECT

private slots:
    void listsChatsNewestFirstWithoutChannels()
    {
        Model model;
        model.apply(chat(1, Private, "9223372036854770001"));
        model.apply(chat(-1001234567890, Group, "9223372036854770002"));
        model.apply(chat(3, Channel, "9223372036854770003"));
        model.apply(chat(4, Private, "0"));
        const QJsonArray rows = model.chats();
        QCOMPARE(rows.size(), 2);
        QCOMPARE(rows[0]["id"].toString(), "-1001234567890");
        QVERIFY(rows[0]["group"].toBool());
        QCOMPARE(rows[1]["id"].toString(), "1");
        QVERIFY(!model.knows(3));
    }

    void followsPositions()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        // Another list must not hide a chat from the main one.
        model.apply(json(R"({"@type":"updateChatPosition","chat_id":1,
            "position":{"list":{"@type":"chatListFolder"},"order":"0"}})"));
        QCOMPARE(model.chats().size(), 1);
        model.apply(json(R"({"@type":"updateChatLastMessage","chat_id":1,"positions":[]})"));
        QCOMPARE(model.chats().size(), 0);
    }

    void namesGroupSendersAndSavedMessages()
    {
        Model model;
        model.apply(json(R"({"@type":"updateOption","name":"my_id","value":{"value":"7"}})"));
        model.apply(json(R"({"@type":"updateUser","user":{"id":7,"first_name":"Ann","last_name":""}})"));
        model.apply(chat(1, Private, "5"));
        model.apply(chat(2, Group, "4"));
        model.open(2);
        model.addHistory(2, {text(2, 30, false)});
        QVERIFY(model.chats().at(0)["self"].toBool());
        QCOMPARE(model.messages().at(0)["sender"].toString(), "Ann");
    }

    void keepsMessagesOfTheOpenChatOnly()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        QCOMPARE(model.apply({{"@type", "updateNewMessage"}, {"message", text(1, 30, false)}}), int(Model::Nothing));
        model.open(1);
        QCOMPARE(model.addHistory(1, {text(1, 30, false), text(1, 5, true)}), 2);
        QCOMPARE(model.addHistory(1, {text(1, 30, false)}), 0);
        QCOMPARE(model.addHistory(2, {text(2, 31, false)}), 0);
        QCOMPARE(model.oldestMessage(), 5);
        QCOMPARE(model.messages().at(0)["id"].toString(), "5");
        model.open(0);
        QCOMPARE(model.messageCount(), 0);
    }

    void tellsReadFromSent()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        model.open(1);
        model.addHistory(1, {text(1, 20, true), text(1, 21, true)});
        QCOMPARE(model.messages().at(0)["status"].toString(), "read");
        QCOMPARE(model.messages().at(1)["status"].toString(), "sent");
        model.apply(json(R"({"@type":"updateChatReadOutbox","chat_id":1,"last_read_outbox_message_id":21})"));
        QCOMPARE(model.messages().at(1)["status"].toString(), "read");
    }

    void marksOnlyIncomingUnread()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        model.open(1);
        model.addHistory(1, {text(1, 9, false), text(1, 11, false), text(1, 12, true), text(1, 13, false)});
        QCOMPARE(model.unreadUpTo(12), QJsonArray({11}));
        QCOMPARE(model.unreadUpTo(99), QJsonArray({11, 13}));
    }

    void followsAMessageBeingSent()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        model.open(1);
        QJsonObject message = text(1, 40, true);
        message["sending_state"] = QJsonObject{{"@type", "messageSendingStatePending"}};
        model.apply({{"@type", "updateNewMessage"}, {"message", message}});
        QVERIFY(model.sending());
        QCOMPARE(model.oldestMessage(), 0);
        QCOMPARE(model.messages().at(0)["status"].toString(), "sending");
        model.apply({{"@type", "updateMessageSendSucceeded"}, {"old_message_id", 40}, {"message", text(1, 41, true)}});
        QVERIFY(!model.sending());
        QCOMPARE(model.messageCount(), 1);
        QCOMPARE(model.messages().at(0)["id"].toString(), "41");
    }

    void aFailedMessageStaysAndIsNotSending()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        model.open(1);
        QJsonObject message = text(1, 40, true);
        message["sending_state"] = QJsonObject{{"@type", "messageSendingStatePending"}};
        model.apply({{"@type", "updateNewMessage"}, {"message", message}});
        model.apply({{"@type", "updateMessageSendFailed"}, {"old_message_id", 40}, {"message", text(1, 40, true)}});
        QVERIFY(!model.sending());
        QCOMPARE(model.messages().at(0)["status"].toString(), "failed");
    }

    void sendingEndsInAChatThatWasClosed()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        QJsonObject message = text(1, 40, true);
        message["sending_state"] = QJsonObject{{"@type", "messageSendingStatePending"}};
        model.apply({{"@type", "updateNewMessage"}, {"message", message}});
        QVERIFY(model.sending());
        model.apply({{"@type", "updateMessageSendSucceeded"}, {"old_message_id", 40}, {"message", text(1, 41, true)}});
        QVERIFY(!model.sending());
    }

    void deletesForGoodOnly()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        model.open(1);
        model.addHistory(1, {text(1, 30, false), text(1, 31, false)});
        model.apply(json(R"({"@type":"updateDeleteMessages","chat_id":1,"message_ids":[30],"is_permanent":true,"from_cache":true})"));
        QCOMPARE(model.messageCount(), 2);
        model.apply(json(R"({"@type":"updateDeleteMessages","chat_id":1,"message_ids":[30],"is_permanent":true,"from_cache":false})"));
        QCOMPARE(model.messageCount(), 1);
    }

    void fetchesTheSmallestSharpPhotoOnce()
    {
        Model model;
        model.apply(chat(1, Private, "5"));
        model.open(1);
        QJsonObject message = text(1, 30, false);
        message["content"] = json(R"({"@type":"messagePhoto","caption":{"text":"look"},"photo":{"sizes":[
            {"width":90,"photo":{"id":1,"local":{}}},{"width":1280,"photo":{"id":3,"local":{}}},
            {"width":320,"photo":{"id":2,"local":{}}}]}})");
        model.addHistory(1, {message});
        QCOMPARE(model.takeWantedPhotos(), QList<int>({2}));
        QVERIFY(model.takeWantedPhotos().isEmpty());
        QCOMPARE(model.messages().at(0)["photo"].toString(), "");
        const QJsonObject done = json(R"({"@type":"updateFile","file":{"id":2,"local":{"is_downloading_completed":true,"path":"/p.jpg"}}})");
        QCOMPARE(model.apply(done), int(Model::Messages));
        QCOMPARE(model.apply(done), int(Model::Nothing));
        QCOMPARE(model.messages().at(0)["photo"].toString(), "/p.jpg");
        QCOMPARE(model.messages().at(0)["kind"].toString(), "photo");
        QCOMPARE(model.messages().at(0)["text"].toString(), "look");
    }

    void neitherFetchesNorShowsACoveredPhoto()
    {
        for (const char *cover : {"is_secret", "has_spoiler"}) {
            Model model;
            model.apply(chat(1, Private, "5"));
            model.open(1);
            QJsonObject message = text(1, 30, false);
            QJsonObject content = json(R"({"@type":"messagePhoto","photo":{"sizes":[{"width":320,
                "photo":{"id":2,"local":{"is_downloading_completed":true,"path":"/p.jpg"}}}]}})");
            content[cover] = true;
            message["content"] = content;
            model.addHistory(1, {message});
            QVERIFY(model.takeWantedPhotos().isEmpty());
            QCOMPARE(model.messages().at(0)["photo"].toString(), "");
            QCOMPARE(model.messages().at(0)["kind"].toString(), "photo");
        }
    }

    void tellsMessagesBeingSentApartByChat()
    {
        Model model;
        for (const int id : {1, 2}) {
            model.apply(chat(id, Private, "5"));
            QJsonObject message = text(id, 40, true);
            message["sending_state"] = QJsonObject{{"@type", "messageSendingStatePending"}};
            model.apply({{"@type", "updateNewMessage"}, {"message", message}});
        }
        model.apply({{"@type", "updateMessageSendSucceeded"}, {"old_message_id", 40}, {"message", text(1, 41, true)}});
        QVERIFY(model.sending());
        model.apply(json(R"({"@type":"updateDeleteMessages","chat_id":2,"message_ids":[40],"is_permanent":true})"));
        QVERIFY(!model.sending());
    }

    void anUnknownChatIsNotCreatedByAnUpdate()
    {
        Model model;
        model.apply(json(R"({"@type":"updateChatLastMessage","chat_id":9,"positions":[{"list":{"@type":"chatListMain"},"order":"1"}]})"));
        QVERIFY(!model.knows(9));
    }
};

QTEST_GUILESS_MAIN(ModelTest)
#include "model_test.moc"
