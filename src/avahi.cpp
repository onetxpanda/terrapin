/*
 * This class runs the libavahi event loop in a background thread, and emits
 * signals for each discovered service in the libavahi callback(s).
 * 
 * This class should probably emit signals when the service goes away,
 * but for simplicity it doesn't do that at the moment.
 */

#include <iostream>

#include <QString>
#include <QDebug>

#include "avahi.hpp"

Q_DECLARE_LOGGING_CATEGORY(avahilogger)
Q_LOGGING_CATEGORY(avahilogger, "avahilogger")

static void resolve_callback(AvahiServiceResolver* resolver,
                             AvahiIfIndex interface,
                             AvahiProtocol protocol,
                             AvahiResolverEvent event,
                             const char* name,
                             const char* type,
                             const char* domain,
                             const char* host_name,
                             const AvahiAddress* address,
                             uint16_t port,
                             AvahiStringList* txt,
                             AvahiLookupResultFlags flags,
                             void* userdata) {
    Avahi *avahi = static_cast<Avahi*>(userdata);

    assert(resolver);

    /* Called whenever a service has been resolved successfully or timed out */
    switch (event) {
        case AVAHI_RESOLVER_FAILURE:
            break;
        case AVAHI_RESOLVER_FOUND: {
            auto list_length = avahi_string_list_length(txt);
            
            AvahiStringList *el = txt;

            QVariantMap vmap;

            for (unsigned int i = 0; i < list_length; i++) {
                if (el) {
                    char *key;
                    char *value;
                    size_t size;
                    if (0 == avahi_string_list_get_pair(el, &key, &value, &size)) {
                        if (key && value) {
                            QString k(key);

                            QByteArray data(value, size);
                            QString v(data);

                            vmap.insert(k, v);
                        }
                        avahi_free(key);
                        avahi_free(value);
                    }
                }
                el = avahi_string_list_get_next(el);
            }

            Q_EMIT avahi->discoveredService(vmap);
        }
    }
    avahi_service_resolver_free(resolver);
}

static void browse_callback(AvahiServiceBrowser* browser,
                            AvahiIfIndex interface,
                            AvahiProtocol protocol,
                            AvahiBrowserEvent event,
                            const char* name,
                            const char* type,
                            const char* domain,
                            AvahiLookupResultFlags flags,
                            void* userdata) {
    Avahi *avahi = static_cast<Avahi*>(userdata);

    assert(avahi);
    assert(browser);

    /* Called whenever a new services becomes available on the LAN or is removed from the LAN */
    switch (event) {
        case AVAHI_BROWSER_FAILURE:
            avahi_simple_poll_quit(avahi->m_simple_poll);
            return;
        case AVAHI_BROWSER_NEW:
            /* We ignore the returned resolver object. In the callback
               function we free it. If the server is terminated before
               the callback function is called the server will free
               the resolver for us. */
            if (!(avahi_service_resolver_new(avahi->m_client, interface, protocol, name, type, domain, AVAHI_PROTO_UNSPEC, (AvahiLookupFlags)0, resolve_callback, avahi))) {
                //fprintf(stderr, "Failed to resolve service '%s': %s\n", name, avahi_strerror(avahi_client_errno(avahi->m_client)));
            }
            break;
        case AVAHI_BROWSER_REMOVE:
        case AVAHI_BROWSER_ALL_FOR_NOW:
        case AVAHI_BROWSER_CACHE_EXHAUSTED:
            break;
    }
}

static void client_callback(AvahiClient* client,
                            AvahiClientState state,
                            void* userdata) {
    Avahi *avahi = static_cast<Avahi*>(userdata);

    assert(client);
    assert(avahi);

    if (state == AVAHI_CLIENT_FAILURE) {
        avahi_simple_poll_quit(avahi->m_simple_poll);
    }
}

Avahi::Avahi(QString service, QObject* parent): QObject{parent}, m_service(service) {}

Avahi::~Avahi() {
    stop();
}

void Avahi::stop() {
    if (m_simple_poll) {
        avahi_simple_poll_quit(m_simple_poll);
    }
}

void Avahi::event_loop() {
    int error;

    if (!(m_simple_poll = avahi_simple_poll_new())) {
        qCritical(avahilogger) << Q_FUNC_INFO << "Failed to create simple poll object";
        return;
    }

    m_client = avahi_client_new(avahi_simple_poll_get(m_simple_poll), (AvahiClientFlags)0, client_callback, this, &error);

    if (!m_client) {
        qCritical(avahilogger) << Q_FUNC_INFO << "failed to create client:" << avahi_strerror(error);
        avahi_simple_poll_free(m_simple_poll);
        m_simple_poll = nullptr;
        return;
    }

    m_sb = avahi_service_browser_new(m_client, AVAHI_IF_UNSPEC, AVAHI_PROTO_UNSPEC, m_service.toUtf8().constData(), NULL, (AvahiLookupFlags)0, browse_callback, this);

    if (!m_sb) {
        qCritical(avahilogger) << Q_FUNC_INFO << "failed to create service browser:" << avahi_strerror(avahi_client_errno(m_client));
        avahi_client_free(m_client);
        m_client = nullptr;
        avahi_simple_poll_free(m_simple_poll);
        m_simple_poll = nullptr;
        return;
    }

    avahi_simple_poll_loop(m_simple_poll);
    
    qCritical(avahilogger) << Q_FUNC_INFO << "service browser stopped";

    if (m_sb) {
        avahi_service_browser_free(m_sb);
        m_sb = nullptr;
    }

    if (m_client) {
        avahi_client_free(m_client);
        m_client = nullptr;
    }
    
    if (m_simple_poll) {
        avahi_simple_poll_free(m_simple_poll);
        m_simple_poll = nullptr;
    }
}
