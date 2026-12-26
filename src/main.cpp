#include "app/Application.h"

#include <QSocketNotifier>

#include <cstdio>
#include <signal.h>
#include <sys/signalfd.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    // Block these before Qt starts threads. Deliver stop requests on the Qt event loop.
    sigset_t signalsToHandle;
    sigemptyset(&signalsToHandle);
    sigaddset(&signalsToHandle, SIGTERM);
    sigaddset(&signalsToHandle, SIGINT);
    if (sigprocmask(SIG_BLOCK, &signalsToHandle, nullptr) == -1) {
        std::perror("sigprocmask");
        return 1;
    }

    const int fd = signalfd(-1, &signalsToHandle, SFD_CLOEXEC | SFD_NONBLOCK);
    if (fd == -1) {
        std::perror("signalfd");
        return 1;
    }

    int result;
    {
        Application application(argc, argv);
        QSocketNotifier stopRequest(fd, QSocketNotifier::Read);
        QObject::connect(&stopRequest, &QSocketNotifier::activated, [&stopRequest] {
            stopRequest.setEnabled(false);
            QCoreApplication::quit();
        });
        result = application.run();
    }
    close(fd);
    return result;
}
