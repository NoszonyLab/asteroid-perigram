// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QPair>
#include <QSet>
#include <QString>

// What TDLib told about the chats, kept small: no channels, and messages only
// of the chat that is open.
class Model
{
public:
    enum Change { Nothing = 0, Chats = 1, Messages = 2 };

    // Takes in an update and returns what it changed.
    int apply(const QJsonObject &update);
    void clear();

    // The main list, newest first.
    QJsonArray chats() const;
    bool knows(qint64 chat) const { return m_chats.contains(chat); }

    void open(qint64 chat);
    qint64 opened() const { return m_open; }
    // Takes in a page of history and returns how many messages are new.
    int addHistory(qint64 chat, const QJsonArray &messages);
    // The open chat, oldest first.
    QJsonArray messages() const;
    int messageCount() const { return int(m_messages.size()); }
    // Zero if there is none; a message being sent does not count.
    qint64 oldestMessage() const;
    // Incoming messages up to `last`, for marking them as read.
    QJsonArray unreadUpTo(qint64 last) const;

    // Photos of the open chat that have no file yet; each is named once.
    QList<int> takeWantedPhotos();

    bool sending() const { return !m_sending.isEmpty(); }

private:
    struct Chat {
        QString title;
        qint64 user = 0; // of a private chat
        qint64 order = 0; // zero: not in the main list
        int unread = 0;
        qint64 readInbox = 0;
        qint64 readOutbox = 0;
        QJsonObject last;
    };

    int newChat(const QJsonObject &chat);
    void setPosition(Chat &chat, const QJsonObject &position);
    int setLast(const QJsonObject &update);
    int newMessage(const QJsonObject &message);
    int sent(const QJsonObject &update, bool failed);
    int newContent(const QJsonObject &update);
    int deleted(const QJsonObject &update);
    int newFile(const QJsonObject &file);
    int newUser(const QJsonObject &user);
    void store(const QJsonObject &message);
    QString sender(const QJsonObject &message) const;
    QJsonObject describe(const QJsonObject &message) const;

    QHash<qint64, Chat> m_chats;
    QHash<qint64, QString> m_users;
    qint64 m_me = 0;
    qint64 m_open = 0;
    QMap<qint64, QJsonObject> m_messages;
    QHash<int, QString> m_files; // of the photos of the open chat
    QSet<int> m_wanted;
    QSet<QPair<qint64, qint64>> m_sending; // chat and message
};
