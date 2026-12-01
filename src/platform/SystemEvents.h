#pragma once

#include <memory>

#include <QObject>

// Reports Windows time changes and wake-ups from sleep, so the scheduler can re-plan.
// On other platforms nothing is ever emitted.
class SystemEvents : public QObject
{
    Q_OBJECT

public:
    explicit SystemEvents(QObject *parent = nullptr);
    ~SystemEvents() override;

signals:
    void clockChanged();
    void resumedFromSleep();

private:
    struct Filter;
    std::unique_ptr<Filter> m_filter;
};
