// SPDX-License-Identifier: GPL-3.0-or-later
#include "tdtelegram.h"

#include <td/telegram/td_json_client.h>

#include <QJsonDocument>

TdTelegram::TdTelegram(QObject *parent)
    : Telegram(parent)
{
    // Even the errors hold messages, which must not get into the journal.
    td_execute(R"({"@type":"setLogStream","log_stream":{"@type":"logStreamEmpty"}})");
    td_execute(R"({"@type":"setLogVerbosityLevel","new_verbosity_level":0})");
}

TdTelegram::~TdTelegram()
{
    m_stop = true;
    if (m_thread.joinable())
        m_thread.join();
}

void TdTelegram::start()
{
    m_answers.clear();
    m_client = td_create_client_id();
    // A client starts with the first request.
    send({{"@type", "getOption"}, {"name", "version"}});
    if (!m_thread.joinable())
        m_thread = std::thread(&TdTelegram::receive, this);
}

void TdTelegram::send(QJsonObject request, Answer answer)
{
    if (answer) {
        const QString key = QString::number(++m_last);
        request["@extra"] = key;
        m_answers.insert(key, std::move(answer));
    }
    td_send(m_client, QJsonDocument(request).toJson(QJsonDocument::Compact).constData());
}

void TdTelegram::receive()
{
    while (!m_stop) {
        // The text is only valid until the next call.
        if (const char *json = td_receive(1.0))
            QMetaObject::invokeMethod(this, [this, copy = QByteArray(json)] { take(copy); }, Qt::QueuedConnection);
    }
}

void TdTelegram::take(const QByteArray &json)
{
    const QJsonObject object = QJsonDocument::fromJson(json).object();
    if (object["@client_id"].toInt() != m_client)
        return;
    const QString key = object["@extra"].toString();
    if (!key.isEmpty()) {
        if (const Answer answer = m_answers.take(key))
            answer(object);
    } else if (object["@type"].toString().startsWith("update")) {
        emit updated(object);
    }
}
