// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "telegram.h"

#include <QHash>

#include <atomic>
#include <thread>

// A TDLib client. Everything is called and delivered on the thread of Qt; only
// the waiting for TDLib happens elsewhere.
class TdTelegram : public Telegram
{
    Q_OBJECT

public:
    explicit TdTelegram(QObject *parent = nullptr);
    ~TdTelegram() override;

    void start() override;
    void send(QJsonObject request, Answer answer = {}) override;

private:
    void receive();
    void take(const QByteArray &json);

    int m_client = 0;
    qint64 m_last = 0;
    QHash<QString, Answer> m_answers;
    std::atomic<bool> m_stop{false};
    std::thread m_thread;
};
