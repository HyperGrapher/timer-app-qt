#pragma once

#include <QAbstractListModel>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

namespace timertool {
class Scheduler;
}

// List of alarms for the Alarm tab. Enabled alarms by next time, then disabled ones.
class AlarmModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("AlarmModel is created by the application.")
    Q_PROPERTY(int enabledCount READ enabledCount NOTIFY changed)
    Q_PROPERTY(bool ticking READ isTicking WRITE setTicking NOTIFY tickingChanged)
    Q_PROPERTY(QString defaultSound READ defaultSound WRITE setDefaultSound NOTIFY defaultSoundChanged)

public:
    enum Role
    {
        IdRole = Qt::UserRole + 1,
        NameRole,
        EnabledRole,
        NextTextRole,
        RelativeTextRole,
        SummaryRole,
        TimeTextRole,
        HasSoundRole,
        HasCommandRole,
        WarningRole
    };

    AlarmModel(timertool::Scheduler &scheduler, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    [[nodiscard]] int enabledCount() const;
    [[nodiscard]] bool isTicking() const { return m_tick.isActive(); }
    void setTicking(bool ticking);
    [[nodiscard]] QString defaultSound() const { return m_defaultSound; }
    void setDefaultSound(const QString &path);

    Q_INVOKABLE QVariantMap newDraft() const;
    Q_INVOKABLE QVariantMap draft(qint64 id) const;
    Q_INVOKABLE QString validate(const QVariantMap &draft) const;
    Q_INVOKABLE bool commandNeedsAcknowledgment(const QVariantMap &draft) const;
    // Returns an error message, or an empty string after saving.
    Q_INVOKABLE QString save(const QVariantMap &draft);
    // Returns an error message (for example "date is in the past") or an empty string.
    Q_INVOKABLE QString setEnabled(qint64 id, bool enabled);
    Q_INVOKABLE void remove(qint64 id);
    Q_INVOKABLE bool isEnabled(qint64 id) const;

signals:
    void changed();
    void tickingChanged();
    void defaultSoundChanged();

private:
    void rebuild();
    void refreshRelativeTimes();
    [[nodiscard]] QString relativeText(qint64 seconds) const;

    timertool::Scheduler &m_scheduler;
    QVector<qint64> m_ids;
    QVector<QString> m_shownRelative;
    QTimer m_tick;
    QString m_defaultSound;
};
