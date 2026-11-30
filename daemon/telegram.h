// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QJsonObject>
#include <QObject>

#include <functional>

// A connection to Telegram, as the service sees it; the tests have their own.
class Telegram : public QObject
{
    Q_OBJECT

public:
    // Gets the answer, which may be an object of the type `error`.
    using Answer = std::function<void(const QJsonObject &)>;

    using QObject::QObject;

    // Starts over with a new client, as a closed one cannot be used again.
    virtual void start() = 0;
    virtual void send(QJsonObject request, Answer answer = {}) = 0;

signals:
    void updated(const QJsonObject &update);
};

inline bool isError(const QJsonObject &answer)
{
    return answer["@type"].toString() == "error";
}
