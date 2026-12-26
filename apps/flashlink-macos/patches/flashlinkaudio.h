#pragma once

#include "backend/identitymanager.h"
#include "backend/nvaddress.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QSslSocket>
#include <condition_variable>
#include <thread>

// One owner and monotonically increasing sequence per stream. The host
// ignores volume for controller + mute, including at disconnect.
class FlashLinkAudio {
    const NvAddress address;
    const QByteArray fingerprint = qgetenv("FLASHLINK_HOST_FINGERPRINT");
    const QSslConfiguration config = IdentityManager::get()->getSslConfig();
    const qint64 id = QDateTime::currentMSecsSinceEpoch();
    quint64 sequence = 0;
    std::mutex mutex;
    std::condition_variable changed;
    std::thread worker;
    bool live = false;
    bool stopping = false;

    bool report(const char* phase) {
        QSslSocket socket;
        socket.setSslConfiguration(config);
        socket.setReadBufferSize(128);
        // The paired host uses a self-signed certificate. Pin the leaf even
        // when the system trust store would accept a different certificate.
        auto pinned = [&] {
            return fingerprint.size() == 64 && !socket.peerCertificate().isNull() &&
                socket.peerCertificate().digest(QCryptographicHash::Sha256).toHex() == fingerprint;
        };
        QObject::connect(&socket, &QSslSocket::sslErrors, &socket,
                         [&](const QList<QSslError>&) {
            if (pinned()) socket.ignoreSslErrors();
        });
        QDeadlineTimer deadline(3000);
        socket.connectToHostEncrypted(address.address(), address.port() - 8);
        if (!socket.waitForEncrypted(3000) || !pinned()) return false;

        QByteArray line = "FLASHLINK_STREAM/2 " + QByteArray::number(id) + " " +
            QByteArray::number(++sequence) + " " + phase + " controller mute 0 0\n";
        if (socket.write(line) != line.size()) return false;
        while (!socket.canReadLine()) {
            if (deadline.hasExpired() || !socket.waitForReadyRead(int(deadline.remainingTime()))) return false;
        }
        return socket.readLine() == "OK\n";
    }

public:
    explicit FlashLinkAudio(const NvAddress& endpoint) : address(endpoint) {}

    bool prepare() {
        if (!report("prepare")) {
            report("cancel");
            return false;
        }
        worker = std::thread([this] {
            std::unique_lock<std::mutex> lock(mutex);
            while (!stopping) {
                bool started = live;
                if (started) {
                    lock.unlock();
                    if (!report("live")) qWarning("FlashLink audio heartbeat failed");
                    lock.lock();
                }
                if (changed.wait_for(lock, std::chrono::seconds(started ? 1 : 5),
                                     [&] { return stopping || started != live; })) continue;
                if (!started) {
                    lock.unlock();
                    if (!report("prepare")) qWarning("FlashLink audio preparation expired");
                    lock.lock();
                }
            }
            lock.unlock();
            if (!report(live ? "end" : "cancel")) qWarning("FlashLink audio cleanup failed");
        });
        return true;
    }

    void connected() {
        std::lock_guard<std::mutex> lock(mutex);
        live = true;
        changed.notify_one();
    }

    ~FlashLinkAudio() {
        if (!worker.joinable()) return;
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
            changed.notify_one();
        }
        worker.join();
    }
};
