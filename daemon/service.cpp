// SPDX-License-Identifier: GPL-3.0-or-later
#include "service.h"

#include PERIGRAM_API_HEADER

#include <QDBusConnection>
#include <QJsonDocument>
#include <QStandardPaths>

#include <qrencode.h>

namespace {

constexpr int AnnounceMs = 150;
constexpr int IdleCheckMs = 10000;
// Time for the app to call, when the watch has just woken up.
constexpr int LeaveMs = 3000;
// Differences of two clocks that are no sleep.
constexpr qint64 SleepMs = 1000;
constexpr qint64 OfflineAfter = 45;
constexpr qint64 LeaveAfter = 90;
// How much longer a message may take to leave.
constexpr qint64 LeaveWhileSending = 300;
constexpr int StopMs = 5000;
constexpr int ChatPage = 50;
constexpr int HistoryPage = 20;
constexpr int HistoryRounds = 4;
constexpr int HistoryMax = 200;
constexpr int TextMax = 4096;
constexpr qint64 CacheBytes = 20 * 1024 * 1024;
constexpr int CacheSeconds = 7 * 24 * 3600;

QString text(const QJsonObject &object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

QJsonObject error(const QString &message)
{
    return {{"@type", "error"}, {"message", message}};
}

QJsonObject mainList()
{
    return {{"@type", "chatListMain"}};
}

} // namespace

Service::Service(Telegram &telegram, QObject *parent)
    : QObject(parent)
    , m_telegram(telegram)
{
    connect(&m_telegram, &Telegram::updated, this, &Service::update);
    m_announce.setSingleShot(true);
    m_announce.setInterval(AnnounceMs);
    connect(&m_announce, &QTimer::timeout, this, [this] {
        const int changes = std::exchange(m_changes, 0);
        if (changes & Model::Chats)
            emit ChatsChanged();
        if (changes & Model::Messages)
            emit MessagesChanged();
    });
    m_idle.setInterval(IdleCheckMs);
    connect(&m_idle, &QTimer::timeout, this, &Service::checkIdle);
    m_leave.setSingleShot(true);
    m_leave.setInterval(LeaveMs);
    connect(&m_leave, &QTimer::timeout, this, &Service::leave);
}

qint64 Service::now(clockid_t clock) const
{
    timespec time{};
    clock_gettime(clock, &time);
    return time.tv_sec * 1000LL + time.tv_nsec / 1000000;
}

void Service::start()
{
    m_touched = seconds();
    m_telegram.start();
    m_idle.start();
}

void Service::stop()
{
    if (m_stopping)
        return;
    m_stopping = true;
    m_idle.stop();
    m_leave.stop();
    emit leaving();
    // Never hangs on to a TDLib that does not answer.
    QTimer::singleShot(StopMs, this, &Service::finished);
    m_telegram.send({{"@type", "close"}});
}

void Service::update(const QJsonObject &update)
{
    const QString type = update["@type"].toString();
    if (type == "updateAuthorizationState") {
        authorize(update["authorization_state"].toObject());
    } else if (m_stopping) {
        return;
    } else if (type == "updateConnectionState") {
        const QString state = update["state"].toObject()["@type"].toString();
        const bool connected = state == "connectionStateReady" || state == "connectionStateUpdating";
        if (connected != m_connected) {
            m_connected = connected;
            emit StateChanged(stateJson());
        }
    } else {
        announce(m_model.apply(update));
        fetchPhotos();
    }
}

void Service::authorize(const QJsonObject &state)
{
    const QString type = state["@type"].toString();
    if (m_stopping) {
        if (type == "authorizationStateClosed")
            emit finished();
    } else if (type == "authorizationStateWaitTdlibParameters") {
        const QString data =
            QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/perigram";
        const QString language = QLocale().name().section('_', 0, 0);
        m_telegram.send({{"@type", "setTdlibParameters"},
                         {"use_test_dc", false},
                         {"database_directory", data + "/db"},
                         {"files_directory", data + "/files"},
                         {"database_encryption_key", ""},
                         {"use_file_database", false},
                         {"use_chat_info_database", true},
                         {"use_message_database", true},
                         {"use_secret_chats", false},
                         {"api_id", TELEGRAM_API_ID},
                         {"api_hash", TELEGRAM_API_HASH},
                         {"system_language_code", language.size() == 2 ? language : QString("en")},
                         {"device_model", "AsteroidOS watch"},
                         {"system_version", "AsteroidOS"},
                         {"application_version", PERIGRAM_VERSION}},
                        [this](const QJsonObject &answer) {
                            if (isError(answer))
                                setAuth("failed", answer["message"].toString());
                        });
    } else if (type == "authorizationStateWaitPhoneNumber") {
        setAuth("connecting");
        askForQr();
    } else if (type == "authorizationStateWaitOtherDeviceConfirmation") {
        drawQr(state["link"].toString());
        setAuth("qr");
    } else if (type == "authorizationStateWaitPassword") {
        m_hint = state["password_hint"].toString();
        setAuth("password");
    } else if (type == "authorizationStateReady") {
        setAuth("ready");
        // Told again, as it may have been set before the login.
        m_online = false;
        if (seconds() - m_touched <= OfflineAfter)
            setOnline(true);
        loadChats();
        m_telegram.send({{"@type", "optimizeStorage"},
                         {"size", CacheBytes},
                         {"ttl", CacheSeconds},
                         {"count", -1},
                         {"immunity_delay", 0}});
    } else if (type == "authorizationStateLoggingOut") {
        setAuth("connecting");
    } else if (type == "authorizationStateClosed") {
        m_model.clear();
        m_opening = 0;
        m_opened++;
        m_allChats = false;
        m_loadingChats = false;
        m_loading = false;
        m_online = false;
        m_connected = false;
        announce(Model::Chats | Model::Messages);
        setAuth("connecting");
        m_telegram.start();
    } else if (type != "authorizationStateClosing") {
        setAuth("failed", "Unsupported login step: " + type);
    }
}

void Service::setAuth(const QString &auth, const QString &problem)
{
    if (auth != "qr") {
        m_qr.clear();
        m_qrSize = 0;
    }
    if (auth != "password")
        m_hint.clear();
    if (auth != m_auth)
        qInfo("login: %s", qPrintable(auth));
    m_auth = auth;
    m_problem = problem;
    emit StateChanged(stateJson());
}

void Service::askForQr()
{
    m_telegram.send({{"@type", "requestQrCodeAuthentication"}, {"other_user_ids", QJsonArray()}},
                    [this](const QJsonObject &answer) {
                        if (isError(answer))
                            setAuth("failed", answer["message"].toString());
                    });
}

void Service::drawQr(const QString &link)
{
    m_qr.clear();
    m_qrSize = 0;
    QRcode *code = QRcode_encodeString(link.toUtf8().constData(), 0, QR_ECLEVEL_L, QR_MODE_8, 1);
    if (!code)
        return;
    m_qrSize = code->width;
    for (int i = 0; i < code->width * code->width; i++)
        m_qr += code->data[i] & 1 ? '1' : '0';
    QRcode_free(code);
}

void Service::setOnline(bool online)
{
    if (online == m_online || m_auth != "ready")
        return;
    m_online = online;
    m_telegram.send({{"@type", "setOption"},
                     {"name", "online"},
                     {"value", QJsonObject{{"@type", "optionValueBoolean"}, {"value", online}}}});
}

void Service::loadChats()
{
    if (m_loadingChats || m_allChats || m_auth != "ready")
        return;
    m_loadingChats = true;
    m_telegram.send({{"@type", "loadChats"}, {"chat_list", mainList()}, {"limit", ChatPage}},
                    [this](const QJsonObject &answer) {
                        m_loadingChats = false;
                        // Not found means that there are no more. Another error is not
                        // announced, or the app would ask again at once.
                        if (isError(answer) && answer["code"].toInt() != 404)
                            return;
                        m_allChats = isError(answer);
                        announce(Model::Chats);
                    });
}

void Service::loadHistory(int rounds)
{
    const qint64 chat = m_model.opened();
    if (!chat || m_complete)
        return;
    m_loading = true;
    m_historyProblem.clear();
    const int before = m_model.messageCount();
    m_telegram.send({{"@type", "getChatHistory"},
                     {"chat_id", chat},
                     {"from_message_id", m_model.oldestMessage()},
                     {"offset", 0},
                     {"limit", HistoryPage},
                     {"only_local", false}},
                    [this, chat, before, rounds, opened = m_opened](const QJsonObject &answer) {
                        if (opened != m_opened)
                            return;
                        const QJsonArray messages = answer["messages"].toArray();
                        m_model.addHistory(chat, messages);
                        fetchPhotos();
                        m_loading = false;
                        if (isError(answer))
                            m_historyProblem = answer["message"].toString();
                        // Known messages are not the end: an update may have brought them first.
                        else if (messages.isEmpty() || m_model.messageCount() >= HistoryMax)
                            m_complete = true;
                        // The first answer is often one message, from the database.
                        else if (rounds > 1 && m_model.messageCount() - before < HistoryPage / 2)
                            loadHistory(rounds - 1);
                        announce(Model::Messages);
                    });
}

void Service::fetchPhotos()
{
    for (const int file : m_model.takeWantedPhotos())
        m_telegram.send({{"@type", "downloadFile"},
                         {"file_id", file},
                         {"priority", 1},
                         {"offset", 0},
                         {"limit", 0},
                         {"synchronous", false}},
                        // A file that is there already gets no update.
                        [this](const QJsonObject &answer) {
                            if (!isError(answer))
                                announce(m_model.apply({{"@type", "updateFile"}, {"file", answer}}));
                        });
}

void Service::announce(int changes)
{
    if (!changes)
        return;
    m_changes |= changes;
    if (!m_announce.isActive())
        m_announce.start();
}

bool Service::touch()
{
    if (m_stopping) {
        // The app calls again, which starts the next daemon.
        refuse("Leaving", "org.asteroidos.Perigram.Leaving");
        return false;
    }
    m_touched = seconds();
    m_leave.stop();
    setOnline(true);
    return true;
}

bool Service::idle() const
{
    return seconds() - m_touched > (m_model.sending() ? LeaveWhileSending : LeaveAfter);
}

void Service::checkIdle()
{
    if (seconds() - m_touched > OfflineAfter) {
        Close();
        setOnline(false);
    }
    if (idle() && !m_leave.isActive()) {
        m_slept = slept();
        m_leave.start();
    }
}

void Service::leave()
{
    if (!idle())
        return;
    // The app has not had its time if the watch slept meanwhile.
    const qint64 before = std::exchange(m_slept, slept());
    if (m_slept - before > SleepMs) {
        m_leave.start();
        return;
    }
    qInfo("idle, leaving");
    stop();
}

void Service::withChat(qint64 chat, const Telegram::Answer &done, const std::function<void()> &use)
{
    if (m_model.knows(chat)) {
        use();
        return;
    }
    // Any chat may be meant, but only the first of the list are loaded. An
    // update brings the chat before the answer does.
    m_telegram.send({{"@type", "getChat"}, {"chat_id", chat}},
                    [this, chat, done, use](const QJsonObject &answer) {
                        if (isError(answer))
                            done(answer);
                        else if (m_stopping || !m_model.knows(chat))
                            done(error("No such chat"));
                        else
                            use();
                    });
}

void Service::refuse(const QString &text, const QString &name)
{
    if (calledFromDBus())
        sendErrorReply(name, text);
}

Telegram::Answer Service::reply()
{
    if (!calledFromDBus())
        return [](const QJsonObject &) { };
    setDelayedReply(true);
    return [call = message(), bus = connection()](const QJsonObject &answer) {
        bus.send(isError(answer) ? call.createErrorReply(QDBusError::Failed, answer["message"].toString())
                                 : call.createReply());
    };
}

QString Service::stateJson() const
{
    return text({{"auth", m_auth},
                 {"problem", m_problem},
                 {"hint", m_hint},
                 {"connected", m_connected},
                 {"qr", m_qr},
                 {"qr_size", m_qrSize}});
}

QString Service::GetState()
{
    if (!touch())
        return {};
    return stateJson();
}

QString Service::Chats()
{
    if (!touch())
        return {};
    return text({{"loading", m_loadingChats}, {"complete", m_allChats}, {"chats", m_model.chats()}});
}

void Service::MoreChats()
{
    if (touch())
        loadChats();
}

void Service::Open(const QString &chat)
{
    if (!touch())
        return;
    if (m_auth != "ready") {
        refuse("Not signed in");
        return;
    }
    const qint64 id = chat.toLongLong();
    const Telegram::Answer done = reply();
    m_opening = id;
    withChat(id, done, [this, id, done] {
        if (m_opening != id) {
            done(error("Closed meanwhile"));
            return;
        }
        openChat(id);
        done({});
    });
}

void Service::openChat(qint64 chat)
{
    if (m_model.opened() != chat) {
        closeChat();
        m_model.open(chat);
        m_opened++;
        m_complete = false;
        m_historyProblem.clear();
        m_telegram.send({{"@type", "openChat"}, {"chat_id", chat}});
    }
    if (!m_loading && m_model.messageCount() == 0)
        loadHistory(HistoryRounds);
}

void Service::Close()
{
    m_opening = 0;
    closeChat();
}

void Service::closeChat()
{
    const qint64 chat = m_model.opened();
    if (!chat)
        return;
    m_telegram.send({{"@type", "closeChat"}, {"chat_id", chat}});
    m_model.open(0);
    m_opened++;
    m_loading = false;
}

QString Service::Messages()
{
    if (!touch())
        return {};
    return text({{"chat", QString::number(m_model.opened())},
                 {"loading", m_loading},
                 {"complete", m_complete},
                 {"problem", m_historyProblem},
                 {"messages", m_model.messages()}});
}

void Service::LoadOlder()
{
    if (touch() && !m_loading)
        loadHistory(HistoryRounds);
}

void Service::Seen(const QString &chat, const QString &message)
{
    if (!touch() || chat.toLongLong() != m_model.opened())
        return;
    const QJsonArray ids = m_model.unreadUpTo(message.toLongLong());
    if (!ids.isEmpty())
        m_telegram.send({{"@type", "viewMessages"},
                         {"chat_id", m_model.opened()},
                         {"message_ids", ids},
                         {"force_read", false}});
}

void Service::Send(const QString &chat, const QString &text, const QString &replyTo)
{
    if (!touch())
        return;
    const QString trimmed = text.trimmed();
    if (m_auth != "ready") {
        refuse("Not signed in");
        return;
    }
    if (trimmed.isEmpty() || trimmed.size() > TextMax) {
        refuse("Nothing to send");
        return;
    }
    const qint64 id = chat.toLongLong();
    QJsonObject request{
        {"@type", "sendMessage"},
        {"chat_id", id},
        {"input_message_content",
         QJsonObject{{"@type", "inputMessageText"},
                     {"text", QJsonObject{{"@type", "formattedText"}, {"text", trimmed}}},
                     {"clear_draft", false}}},
    };
    if (const qint64 to = replyTo.toLongLong())
        request["reply_to"] = QJsonObject{{"@type", "inputMessageReplyToMessage"}, {"message_id", to}};
    const Telegram::Answer done = reply();
    withChat(id, done, [this, request, done] { m_telegram.send(request, done); });
}

void Service::SubmitPassword(const QString &password)
{
    if (touch())
        m_telegram.send({{"@type", "checkAuthenticationPassword"}, {"password", password}}, reply());
}

void Service::Retry()
{
    if (!touch() || m_auth != "failed")
        return;
    setAuth("connecting");
    // The state that failed comes again from a new client.
    m_telegram.send({{"@type", "close"}});
}

void Service::LogOut()
{
    if (touch())
        m_telegram.send({{"@type", "logOut"}}, reply());
}
