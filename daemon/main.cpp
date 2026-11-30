// SPDX-License-Identifier: GPL-3.0-or-later
#include "service.h"
#include "tdtelegram.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QSocketNotifier>

#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <unistd.h>

static int signalPipe[2];

static void onSignal(int)
{
    const char byte = 0;
    [[maybe_unused]] const auto written = write(signalPipe[1], &byte, 1);
}

int main(int argc, char *argv[])
{
    // The messages are for nobody else on the watch.
    umask(077);
    QCoreApplication app(argc, argv);
    TdTelegram telegram;
    Service service(telegram);

    QObject::connect(&service, &Service::finished, &app, &QCoreApplication::quit, Qt::QueuedConnection);
    if (pipe2(signalPipe, O_CLOEXEC | O_NONBLOCK) != 0)
        return 1;
    QSocketNotifier notifier(signalPipe[0], QSocketNotifier::Read);
    QObject::connect(&notifier, &QSocketNotifier::activated, &service, [&] {
        char byte;
        while (read(signalPipe[0], &byte, 1) > 0) { }
        service.stop();
    });
    struct sigaction action{};
    action.sa_handler = onSignal;
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);

    auto bus = QDBusConnection::sessionBus();
    if (!bus.registerObject("/org/asteroidos/Perigram", &service,
                            QDBusConnection::ExportScriptableSlots | QDBusConnection::ExportScriptableSignals)
        || !bus.registerService("org.asteroidos.Perigram")) {
        qCritical("D-Bus: %s", qPrintable(bus.lastError().message()));
        return 1;
    }
    // A call from now on starts the next daemon: systemd stops a unit of the
    // type dbus that gave up its name, and starts it again only once this
    // process is gone, so the two never share the database.
    QObject::connect(&service, &Service::leaving, &service, [&bus] {
        bus.unregisterService("org.asteroidos.Perigram");
    });
    service.start();
    return app.exec();
}
