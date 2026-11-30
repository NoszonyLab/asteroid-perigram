// SPDX-License-Identifier: GPL-3.0-or-later
#include "model.h"

#include <algorithm>

namespace {

constexpr int PhotoWidth = 250;

qint64 number(const QJsonValue &value)
{
    // TDLib writes 64-bit numbers as strings.
    return value.isString() ? value.toString().toLongLong() : value.toInteger();
}

QString type(const QJsonObject &object)
{
    return object["@type"].toString();
}

struct Content {
    QString kind;
    QString text;
};

Content read(const QJsonObject &content)
{
    const QString name = type(content);
    const QString caption = content["caption"].toObject()["text"].toString();
    if (name == "messageText")
        return {"text", content["text"].toObject()["text"].toString()};
    if (name == "messageAnimatedEmoji" || name == "messageDice")
        return {"text", content["emoji"].toString()};
    if (name == "messageSticker")
        return {"sticker", content["sticker"].toObject()["emoji"].toString()};
    if (name == "messagePhoto")
        return {"photo", caption};
    if (name == "messageVideo" || name == "messageVideoNote" || name == "messageAnimation")
        return {"video", caption};
    if (name == "messageVoiceNote")
        return {"voice", caption};
    if (name == "messageAudio")
        return {"audio", caption};
    if (name == "messageDocument") {
        const QString file = content["document"].toObject()["file_name"].toString();
        return {"file", caption.isEmpty() ? file : file + '\n' + caption};
    }
    if (name == "messageLocation" || name == "messageVenue")
        return {"location", content["venue"].toObject()["title"].toString()};
    if (name == "messageContact")
        return {"contact", content["contact"].toObject()["first_name"].toString()};
    if (name == "messagePoll")
        return {"poll", content["poll"].toObject()["question"].toObject()["text"].toString()};
    if (name == "messageCall")
        return {"call", {}};
    return {"other", {}};
}

// The smallest size that is still sharp on a watch.
QJsonObject photoFile(const QJsonObject &content)
{
    if (type(content) != "messagePhoto")
        return {};
    // Meant to be covered until it is tapped.
    if (content["is_secret"].toBool() || content["has_spoiler"].toBool())
        return {};
    QJsonObject best;
    int width = 0;
    for (const QJsonValue &value : content["photo"].toObject()["sizes"].toArray()) {
        const QJsonObject size = value.toObject();
        const int now = size["width"].toInt();
        const bool better = width < PhotoWidth ? now > width : now >= PhotoWidth && now < width;
        if (best.isEmpty() || better) {
            best = size["photo"].toObject();
            width = now;
        }
    }
    return best;
}

} // namespace

int Model::apply(const QJsonObject &update)
{
    const QString name = type(update);
    if (name == "updateNewChat")
        return newChat(update["chat"].toObject());
    if (name == "updateUser")
        return newUser(update["user"].toObject());
    if (name == "updateNewMessage")
        return newMessage(update["message"].toObject());
    if (name == "updateMessageContent")
        return newContent(update);
    if (name == "updateMessageSendSucceeded")
        return sent(update, false);
    if (name == "updateMessageSendFailed")
        return sent(update, true);
    if (name == "updateDeleteMessages")
        return deleted(update);
    if (name == "updateFile")
        return newFile(update["file"].toObject());
    if (name == "updateOption" && update["name"].toString() == "my_id") {
        m_me = number(update["value"].toObject()["value"]);
        return Chats;
    }

    const auto chat = m_chats.find(number(update["chat_id"]));
    if (chat == m_chats.end())
        return Nothing;
    if (name == "updateChatTitle") {
        chat->title = update["title"].toString();
        return Chats;
    }
    if (name == "updateChatLastMessage" || name == "updateChatDraftMessage")
        return setLast(update);
    if (name == "updateChatPosition") {
        setPosition(*chat, update["position"].toObject());
        return Chats;
    }
    if (name == "updateChatReadInbox") {
        chat->readInbox = number(update["last_read_inbox_message_id"]);
        chat->unread = update["unread_count"].toInt();
        return Chats;
    }
    if (name == "updateChatReadOutbox") {
        chat->readOutbox = number(update["last_read_outbox_message_id"]);
        return chat.key() == m_open ? Chats | Messages : Chats;
    }
    return Nothing;
}

void Model::clear()
{
    *this = Model();
}

int Model::newChat(const QJsonObject &chat)
{
    const QJsonObject kind = chat["type"].toObject();
    if (type(kind) == "chatTypeSecret" || kind["is_channel"].toBool())
        return Nothing;
    Chat entry;
    entry.title = chat["title"].toString();
    entry.user = type(kind) == "chatTypePrivate" ? number(kind["user_id"]) : 0;
    entry.unread = chat["unread_count"].toInt();
    entry.readInbox = number(chat["last_read_inbox_message_id"]);
    entry.readOutbox = number(chat["last_read_outbox_message_id"]);
    entry.last = chat["last_message"].toObject();
    for (const QJsonValue &position : chat["positions"].toArray())
        setPosition(entry, position.toObject());
    m_chats.insert(number(chat["id"]), entry);
    return Chats;
}

void Model::setPosition(Chat &chat, const QJsonObject &position)
{
    if (type(position["list"].toObject()) == "chatListMain")
        chat.order = number(position["order"]);
}

int Model::setLast(const QJsonObject &update)
{
    Chat &chat = m_chats[number(update["chat_id"])];
    if (type(update) == "updateChatLastMessage")
        chat.last = update["last_message"].toObject();
    // All positions are sent here: one that is missing is gone.
    chat.order = 0;
    for (const QJsonValue &position : update["positions"].toArray())
        setPosition(chat, position.toObject());
    return Chats;
}

int Model::newUser(const QJsonObject &user)
{
    const QString name = (user["first_name"].toString() + ' ' + user["last_name"].toString()).trimmed();
    QString &known = m_users[number(user["id"])];
    if (known == name)
        return Nothing;
    known = name;
    return m_open ? Chats | Messages : Chats;
}

void Model::store(const QJsonObject &message)
{
    const qint64 id = number(message["id"]);
    m_messages.insert(id, message);
    const QJsonObject photo = photoFile(message["content"].toObject());
    if (photo.isEmpty())
        return;
    const int file = photo["id"].toInt();
    const QJsonObject local = photo["local"].toObject();
    if (local["is_downloading_completed"].toBool())
        m_files.insert(file, local["path"].toString());
    else if (!m_files.contains(file)) {
        m_files.insert(file, {});
        m_wanted.insert(file);
    }
}

int Model::newMessage(const QJsonObject &message)
{
    if (type(message["sending_state"].toObject()) == "messageSendingStatePending")
        m_sending.insert({number(message["chat_id"]), number(message["id"])});
    if (!m_open || number(message["chat_id"]) != m_open)
        return Nothing;
    store(message);
    return Messages;
}

int Model::sent(const QJsonObject &update, bool failed)
{
    const qint64 old = number(update["old_message_id"]);
    QJsonObject message = update["message"].toObject();
    m_sending.remove({number(message["chat_id"]), old});
    if (!m_open || number(message["chat_id"]) != m_open)
        return Nothing;
    m_messages.remove(old);
    if (failed && message["sending_state"].toObject().isEmpty())
        message["sending_state"] = QJsonObject{{"@type", "messageSendingStateFailed"}};
    store(message);
    return Messages;
}

int Model::newContent(const QJsonObject &update)
{
    if (!m_open || number(update["chat_id"]) != m_open)
        return Nothing;
    const auto message = m_messages.find(number(update["message_id"]));
    if (message == m_messages.end())
        return Nothing;
    QJsonObject changed = *message;
    changed["content"] = update["new_content"];
    store(changed);
    return Messages;
}

int Model::deleted(const QJsonObject &update)
{
    if (update["from_cache"].toBool() || !update["is_permanent"].toBool())
        return Nothing;
    const qint64 chat = number(update["chat_id"]);
    const bool here = m_open && chat == m_open;
    for (const QJsonValue &id : update["message_ids"].toArray()) {
        m_sending.remove({chat, number(id)});
        if (here)
            m_messages.remove(number(id));
    }
    return here ? Messages : Nothing;
}

int Model::newFile(const QJsonObject &file)
{
    const auto known = m_files.find(file["id"].toInt());
    const QJsonObject local = file["local"].toObject();
    if (known == m_files.end() || !local["is_downloading_completed"].toBool())
        return Nothing;
    const QString path = local["path"].toString();
    if (*known == path)
        return Nothing;
    *known = path;
    return Messages;
}

QString Model::sender(const QJsonObject &message) const
{
    const QJsonObject sender = message["sender_id"].toObject();
    if (type(sender) == "messageSenderUser")
        return m_users.value(number(sender["user_id"]));
    return m_chats.value(number(sender["chat_id"])).title;
}

QJsonObject Model::describe(const QJsonObject &message) const
{
    const Content content = read(message["content"].toObject());
    return {
        {"kind", content.kind},
        {"text", content.text},
        {"out", message["is_outgoing"].toBool()},
        {"date", message["date"].toInteger()},
    };
}

QJsonArray Model::chats() const
{
    QList<qint64> ids;
    for (auto chat = m_chats.begin(); chat != m_chats.end(); ++chat)
        if (chat->order != 0)
            ids.append(chat.key());
    std::sort(ids.begin(), ids.end(), [this](qint64 a, qint64 b) {
        const qint64 first = m_chats[a].order, second = m_chats[b].order;
        return first != second ? first > second : a > b;
    });

    QJsonArray rows;
    for (const qint64 id : std::as_const(ids)) {
        const Chat &chat = m_chats[id];
        QJsonObject row = describe(chat.last);
        // Strings: the ids must get through JavaScript and D-Bus unchanged.
        row["id"] = QString::number(id);
        row["title"] = chat.title;
        row["unread"] = chat.unread;
        row["group"] = chat.user == 0;
        row["self"] = chat.user != 0 && chat.user == m_me;
        row["sender"] = chat.user == 0 ? sender(chat.last) : QString();
        row["empty"] = chat.last.isEmpty();
        rows.append(row);
    }
    return rows;
}

void Model::open(qint64 chat)
{
    if (chat == m_open)
        return;
    m_open = chat;
    m_messages.clear();
    m_files.clear();
    m_wanted.clear();
}

int Model::addHistory(qint64 chat, const QJsonArray &messages)
{
    if (!m_open || chat != m_open)
        return 0;
    int added = 0;
    for (const QJsonValue &value : messages) {
        const QJsonObject message = value.toObject();
        if (message.isEmpty() || m_messages.contains(number(message["id"])))
            continue;
        store(message);
        added++;
    }
    return added;
}

QJsonArray Model::messages() const
{
    const Chat chat = m_chats.value(m_open);
    QJsonArray rows;
    for (auto message = m_messages.begin(); message != m_messages.end(); ++message) {
        QJsonObject row = describe(*message);
        row["id"] = QString::number(message.key());
        row["sender"] = chat.user == 0 && !row["out"].toBool() ? sender(*message) : QString();
        const QString sending = type((*message)["sending_state"].toObject());
        if (sending == "messageSendingStateFailed")
            row["status"] = "failed";
        else if (!sending.isEmpty())
            row["status"] = "sending";
        else
            row["status"] = message.key() <= chat.readOutbox ? "read" : "sent";
        const QJsonObject photo = photoFile((*message)["content"].toObject());
        row["photo"] = photo.isEmpty() ? QString() : m_files.value(photo["id"].toInt());
        rows.append(row);
    }
    return rows;
}

qint64 Model::oldestMessage() const
{
    for (auto message = m_messages.begin(); message != m_messages.end(); ++message)
        if ((*message)["sending_state"].toObject().isEmpty())
            return message.key();
    return 0;
}

QJsonArray Model::unreadUpTo(qint64 last) const
{
    const qint64 read = m_chats.value(m_open).readInbox;
    QJsonArray ids;
    for (auto message = m_messages.upperBound(read); message != m_messages.end(); ++message)
        if (message.key() <= last && !(*message)["is_outgoing"].toBool())
            ids.append(message.key());
    return ids;
}

QList<int> Model::takeWantedPhotos()
{
    const QList<int> files = m_wanted.values();
    m_wanted.clear();
    return files;
}
