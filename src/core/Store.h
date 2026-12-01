#pragma once

#include <QSqlDatabase>
#include <QString>
#include <QVector>

#include "core/Domain.h"

namespace timertool {

// SQLite persistence for timers, alarms and pending completions (schema version 1, the same
// tables as the FLTK app). Everything runs on the calling thread. A database with another
// schema version is deleted and recreated: this is a personal app with no migrations.
class Store
{
public:
    // "directory" is created if missing; the database file is scheduling.db inside it.
    explicit Store(const QString &directory);
    ~Store();
    Store(const Store &) = delete;
    Store &operator=(const Store &) = delete;

    [[nodiscard]] bool isOpen() const { return m_database.isOpen(); }
    [[nodiscard]] QString databasePath() const { return m_path; }

    [[nodiscard]] QVector<Timer> loadTimers() const;
    [[nodiscard]] QVector<Alarm> loadAlarms() const;
    [[nodiscard]] QVector<Completion> loadCompletions() const;

    // Insert (id == 0, id is assigned) or update. Return false on a database error.
    bool saveTimer(Timer &timer) const;
    bool saveAlarm(Alarm &alarm) const;
    bool saveCompletion(Completion &completion) const;
    bool deleteTimer(qint64 id) const;
    bool deleteAlarm(qint64 id) const;
    bool deleteCompletion(qint64 id) const;
    bool clearSchedulingData() const;

    [[nodiscard]] qint64 nextCreationOrder() const;

private:
    bool open();
    void createSchema() const;
    void close();

    QString m_path;
    QString m_connectionName;
    mutable QSqlDatabase m_database;
};

} // namespace timertool
