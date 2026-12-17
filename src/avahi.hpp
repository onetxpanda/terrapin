#ifndef AVAHI_H
#define AVAHI_H

#include <QObject>
#include <QThread>
#include <QHostAddress>
#include <QVariantMap>

#include <avahi-client/client.h>
#include <avahi-client/lookup.h>
#include <avahi-common/simple-watch.h>
#include <avahi-common/malloc.h>
#include <avahi-common/error.h>

class Avahi : public QObject
{
    Q_OBJECT

public:
    explicit Avahi(QString service, QObject *parent = nullptr);
    ~Avahi();

    void stop();

    AvahiClient *m_client = nullptr;
    AvahiServiceBrowser *m_sb = nullptr;
    AvahiSimplePoll *m_simple_poll = nullptr;

public Q_SLOTS:
    void event_loop();

Q_SIGNALS:
    void discoveredService(QVariantMap txt);

private:
    Q_DISABLE_COPY(Avahi)



    QString m_service;
};

#endif // AVAHI_H
