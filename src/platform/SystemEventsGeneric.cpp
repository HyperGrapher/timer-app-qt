#include "platform/SystemEvents.h"

struct SystemEvents::Filter
{
};

SystemEvents::SystemEvents(QObject *parent)
    : QObject(parent)
{
}

SystemEvents::~SystemEvents() = default;
