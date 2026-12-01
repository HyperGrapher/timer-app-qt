#pragma once

#include <QAbstractListModel>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "core/Domain.h"

namespace timertool {
class Scheduler;
}

// List of timers for the Timer tab. Sorted: running (soonest first), paused, completed;
// creation order breaks ties. Countdown text refreshes only while "ticking" (window visible).
class TimerModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("TimerModel is created by the application.")
    Q_PROPERTY(int runningCount READ runningCount NOTIFY changed)
    Q_PROPERTY(bool ticking READ isTicking WRITE setTicking NOTIFY tickingChanged)
    Q_PROPERTY(QString defaultSound READ defaultSound WRITE setDefaultSound NOTIFY defaultSoundChanged)

public:
    enum Role
    {
        IdRole = Qt::UserRole + 1,
        NameRole,
        StateRole, // 0 running, 1 paused, 2 completed
        RemainingTextRole,
        DurationTextRole,
        ProgressRole, // remaining fraction 0..1
        HasSoundRole,
        HasCommandRole,
        WarningRole
    };

    TimerModel(timertool::Scheduler &scheduler, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int runningCount() const;
    [[nodiscard]] bool isTicking() const { return m_tick.isActive(); }
    void setTicking(bool ticking);
    [[nodiscard]] QString defaultSound() const { return m_defaultSound; }
    void setDefaultSound(const QString &path);

    Q_INVOKABLE QVariantMap newDraft() const;
    Q_INVOKABLE QVariantMap draft(qint64 id) const;
    // Empty string when valid, otherwise a message for the editor.
    Q_INVOKABLE QString validate(const QVariantMap &draft) const;
    // True when saving would restart an existing timer (different duration).
    Q_INVOKABLE bool durationChanges(const QVariantMap &draft) const;
    Q_INVOKABLE bool commandNeedsAcknowledgment(const QVariantMap &draft) const;
    // Returns an error message, or an empty string after saving.
    Q_INVOKABLE QString save(const QVariantMap &draft);
    Q_INVOKABLE void pauseOrResume(qint64 id);
    Q_INVOKABLE void restart(qint64 id);
    Q_INVOKABLE void remove(qint64 id);
    Q_INVOKABLE bool isRunning(qint64 id) const;

signals:
    void changed();
    void tickingChanged();
    void defaultSoundChanged();

private:
    [[nodiscard]] timertool::Timer timerFromDraft(const QVariantMap &draft) const;
    void rebuild();
    void refreshCountdowns();

    timertool::Scheduler &m_scheduler;
    QVector<qint64> m_ids; // sorted
    QVector<qint64> m_shownSeconds;
    QTimer m_tick;
    QString m_defaultSound;
};
