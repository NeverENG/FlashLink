#include "flashlinkaudio.h"
#include <QCoreApplication>
#include <QFile>

IdentityManager::IdentityManager() = default;
IdentityManager* IdentityManager::get() {
    static IdentityManager manager;
    return &manager;
}
QSslConfiguration IdentityManager::getSslConfig() {
    auto config = QSslConfiguration::defaultConfiguration();
    config.setLocalCertificate(QSslCertificate::fromPath("client.pem").first());
    QFile key("client.key");
    if (!key.open(QIODevice::ReadOnly)) qFatal("Missing client key");
    config.setPrivateKey(QSslKey(&key, QSsl::Rsa));
    return config;
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    FlashLinkAudio audio(NvAddress(QStringLiteral("127.0.0.1"), atoi(argv[1]) + 8));
    if (!audio.prepare()) return 2;
    if (QByteArray(argv[2]) == "live") {
        audio.connected();
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    }
    return 0;
}
