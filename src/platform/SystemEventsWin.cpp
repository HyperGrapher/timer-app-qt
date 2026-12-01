#include "platform/SystemEvents.h"

#include <QAbstractNativeEventFilter>
#include <QCoreApplication>

#define NOMINMAX
#include <windows.h>

struct SystemEvents::Filter : QAbstractNativeEventFilter
{
    explicit Filter(SystemEvents &owner)
        : owner(owner)
    {
    }

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *) override
    {
        if (eventType != "windows_generic_MSG") {
            return false;
        }
        const MSG *msg = static_cast<const MSG *>(message);
        if (msg->message == WM_TIMECHANGE) {
            emit owner.clockChanged();
        } else if (msg->message == WM_POWERBROADCAST && msg->wParam == PBT_APMRESUMEAUTOMATIC) {
            emit owner.resumedFromSleep();
        }
        return false; // never consume: Qt and Windows still need these messages
    }

    SystemEvents &owner;
};

SystemEvents::SystemEvents(QObject *parent)
    : QObject(parent)
    , m_filter(std::make_unique<Filter>(*this))
{
    QCoreApplication::instance()->installNativeEventFilter(m_filter.get());
}

SystemEvents::~SystemEvents()
{
    if (QCoreApplication::instance()) {
        QCoreApplication::instance()->removeNativeEventFilter(m_filter.get());
    }
}
