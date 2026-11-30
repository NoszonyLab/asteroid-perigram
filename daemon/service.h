// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "model.h"
#include "telegram.h"

#include <QDBusContext>
#include <QDBusError>
#include <QDBusMessage>
#include <QObject>
#include <QTimer>

#include <time.h>

// `org.asteroidos.Perigram1`. Answers are JSON: the QML side reads them with
// one call. Ids are strings, as JavaScript would round the larger ones.
class Service : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.asteroidos.Perigram1")

public:
    explicit Service(Telegram &telegram, QObject *parent = nullptr);

    void start();
    // Gives up the name, closes the database, then emits finished(). Calls that
    // still come are refused.
    void stop();

public slots:
    // Asked now and then, also keeps the daemon from leaving while the app is
    // open.
    Q_SCRIPTABLE QString GetState();
    Q_SCRIPTABLE QString Chats();
    Q_SCRIPTABLE void MoreChats();
    Q_SCRIPTABLE void Open(const QString &chat);
    Q_SCRIPTABLE void Close();
    Q_SCRIPTABLE QString Messages();
    Q_SCRIPTABLE void LoadOlder();
    // This chat, if it is the open one, was shown up to this message.
    Q_SCRIPTABLE void Seen(const QString &chat, const QString &message);
    Q_SCRIPTABLE void Send(const QString &chat, const QString &text, const QString &replyTo);
    Q_SCRIPTABLE void SubmitPassword(const QString &password);
    Q_SCRIPTABLE void Retry();
    Q_SCRIPTABLE void LogOut();

signals:
    Q_SCRIPTABLE void StateChanged(const QString &state);
    Q_SCRIPTABLE void ChatsChanged();
    Q_SCRIPTABLE void MessagesChanged();

    // The name on the bus must be released before this returns.
    void leaving();
    void finished();

protected:
    // In milliseconds.
    virtual qint64 now(clockid_t clock) const;

private:
    void update(const QJsonObject &update);
    void authorize(const QJsonObject &state);
    void setAuth(const QString &auth, const QString &problem = {});
    void askForQr();
    void drawQr(const QString &link);
    void setOnline(bool online);
    void loadChats();
    void loadHistory(int rounds);
    void fetchPhotos();
    void announce(int changes);
    // False if the call is refused, as the daemon is leaving.
    bool touch();
    bool idle() const;
    void checkIdle();
    void leave();
    // Goes on while the watch sleeps, unlike the clocks of Qt.
    qint64 seconds() const { return now(CLOCK_BOOTTIME) / 1000; }
    qint64 slept() const { return now(CLOCK_BOOTTIME) - now(CLOCK_MONOTONIC); }
    // Calls `use` with the chat loaded, or answers with an error.
    void withChat(qint64 chat, const Telegram::Answer &done, const std::function<void()> &use);
    void openChat(qint64 chat);
    void closeChat();
    // Fails the current call.
    void refuse(const QString &text, const QString &name = QDBusError::errorString(QDBusError::InvalidArgs));
    // Answers the current call when TDLib has answered.
    Telegram::Answer reply();
    QString stateJson() const;

    Telegram &m_telegram;
    Model m_model;
    QString m_auth = "connecting";
    QString m_problem;
    QString m_hint;
    QString m_qr;
    int m_qrSize = 0;
    bool m_connected = false;
    bool m_online = false;
    // The chat that was asked for last, which may not be loaded yet.
    qint64 m_opening = 0;
    // Counts the openings, so that answers to an earlier one are told apart.
    int m_opened = 0;
    bool m_loading = false;
    bool m_complete = false;
    QString m_historyProblem;
    bool m_allChats = false;
    bool m_loadingChats = false;
    bool m_stopping = false;
    int m_changes = 0;
    qint64 m_touched = 0;
    qint64 m_slept = 0;
    QTimer m_announce;
    QTimer m_idle{this};
    QTimer m_leave{this};
};
