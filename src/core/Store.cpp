#include "core/Store.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlError>
#include <QDebug>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace timertool {
namespace {

constexpr int kSchemaVersion = 1;

// SQLite columns are NOT NULL; a null QString would bind as NULL.
QString text(const QString &value)
{
    return value.isNull() ? QStringLiteral("") : value;
}

void bindCommand(QSqlQuery &query, const CommandConfig &command)
{
    query.addBindValue(command.isEnabled);
    query.addBindValue(text(command.target));
    query.addBindValue(text(command.arguments));
    query.addBindValue(text(command.workingDirectory));
    query.addBindValue(command.shouldShowWindow);
}

CommandConfig readCommand(const QSqlQuery &query, int first)
{
    CommandConfig command;
    command.isEnabled = query.value(first).toBool();
    command.target = query.value(first + 1).toString();
    command.arguments = query.value(first + 2).toString();
    command.workingDirectory = query.value(first + 3).toString();
    command.shouldShowWindow = query.value(first + 4).toBool();
    return command;
}

// Runs an INSERT (id == 0) or UPDATE prepared by the caller and assigns the new id.
bool finishSave(QSqlQuery &query, qint64 &id)
{
    if (!query.exec()) {
        qWarning("Store: %s", qPrintable(query.lastError().text()));
        return false;
    }
    if (id == 0) {
        id = query.lastInsertId().toLongLong();
    }
    return true;
}

} // namespace

Store::Store(const QString &directory)
{
    QDir().mkpath(directory);
    m_path = QDir(directory).filePath(QStringLiteral("scheduling.db"));
    m_connectionName = QUuid::createUuid().toString();

    if (!open()) {
        return;
    }
    QSqlQuery version(m_database);
    const bool isCurrent = version.exec(QStringLiteral("PRAGMA user_version")) && version.next()
                           && (version.value(0).toInt() == kSchemaVersion
                               || QFileInfo(m_path).size() == 0 || m_database.tables().isEmpty());
    if (!isCurrent) {
        close();
        QFile::remove(m_path);
        QFile::remove(m_path + QStringLiteral("-wal"));
        QFile::remove(m_path + QStringLiteral("-shm"));
        if (!open()) {
            return;
        }
    }
    createSchema();
}

Store::~Store()
{
    close();
}

bool Store::open()
{
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(m_path);
    return m_database.open();
}

void Store::close()
{
    if (m_database.isValid()) {
        m_database.close();
    }
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

void Store::createSchema() const
{
    QSqlQuery query(m_database);
    query.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    query.exec(QStringLiteral("PRAGMA synchronous=FULL"));
    query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS timers("
        "id INTEGER PRIMARY KEY, name TEXT NOT NULL, duration_seconds INTEGER NOT NULL, "
        "remaining_seconds INTEGER NOT NULL, deadline INTEGER NOT NULL, state INTEGER NOT NULL, "
        "sound_path TEXT NOT NULL, command_enabled INTEGER NOT NULL, command_target TEXT NOT NULL, "
        "command_arguments TEXT NOT NULL, command_working_directory TEXT NOT NULL, "
        "command_show_window INTEGER NOT NULL, command_error TEXT NOT NULL, creation_order INTEGER NOT NULL)"));
    query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS alarms("
        "id INTEGER PRIMARY KEY, name TEXT NOT NULL, hour INTEGER NOT NULL, minute INTEGER NOT NULL, "
        "second INTEGER NOT NULL, mode INTEGER NOT NULL, year INTEGER NOT NULL, month INTEGER NOT NULL, "
        "day INTEGER NOT NULL, weekday_mask INTEGER NOT NULL, enabled INTEGER NOT NULL, "
        "next_occurrence INTEGER NOT NULL, last_occurrence_key TEXT NOT NULL, sound_path TEXT NOT NULL, "
        "command_enabled INTEGER NOT NULL, command_target TEXT NOT NULL, command_arguments TEXT NOT NULL, "
        "command_working_directory TEXT NOT NULL, command_show_window INTEGER NOT NULL, "
        "command_error TEXT NOT NULL, creation_order INTEGER NOT NULL)"));
    query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS completions("
        "id INTEGER PRIMARY KEY, item_type INTEGER NOT NULL, item_id INTEGER NOT NULL, name TEXT NOT NULL, "
        "sound_path TEXT NOT NULL, command_enabled INTEGER NOT NULL, command_target TEXT NOT NULL, "
        "command_arguments TEXT NOT NULL, command_working_directory TEXT NOT NULL, "
        "command_show_window INTEGER NOT NULL, command_processed INTEGER NOT NULL, created_at INTEGER NOT NULL)"));
    query.exec(QStringLiteral("PRAGMA user_version=%1").arg(kSchemaVersion));
}

QVector<Timer> Store::loadTimers() const
{
    QVector<Timer> timers;
    QSqlQuery query(m_database);
    query.exec(QStringLiteral(
        "SELECT id,name,duration_seconds,remaining_seconds,deadline,state,sound_path,"
        "command_enabled,command_target,command_arguments,command_working_directory,"
        "command_show_window,command_error,creation_order FROM timers ORDER BY creation_order"));
    while (query.next()) {
        Timer timer;
        timer.id = query.value(0).toLongLong();
        timer.name = query.value(1).toString();
        timer.durationSeconds = query.value(2).toLongLong();
        timer.remainingSeconds = query.value(3).toLongLong();
        timer.deadline = query.value(4).toLongLong();
        timer.state = static_cast<TimerState>(query.value(5).toInt());
        timer.soundPath = query.value(6).toString();
        timer.command = readCommand(query, 7);
        timer.commandError = query.value(12).toString();
        timer.creationOrder = query.value(13).toLongLong();
        timers.append(timer);
    }
    return timers;
}

QVector<Alarm> Store::loadAlarms() const
{
    QVector<Alarm> alarms;
    QSqlQuery query(m_database);
    query.exec(QStringLiteral(
        "SELECT id,name,hour,minute,second,mode,year,month,day,weekday_mask,enabled,next_occurrence,"
        "last_occurrence_key,sound_path,command_enabled,command_target,command_arguments,"
        "command_working_directory,command_show_window,command_error,creation_order "
        "FROM alarms ORDER BY creation_order"));
    while (query.next()) {
        Alarm alarm;
        alarm.id = query.value(0).toLongLong();
        alarm.name = query.value(1).toString();
        alarm.hour = query.value(2).toInt();
        alarm.minute = query.value(3).toInt();
        alarm.second = query.value(4).toInt();
        alarm.mode = static_cast<AlarmMode>(query.value(5).toInt());
        alarm.year = query.value(6).toInt();
        alarm.month = query.value(7).toInt();
        alarm.day = query.value(8).toInt();
        alarm.weekdayMask = query.value(9).toUInt();
        alarm.isEnabled = query.value(10).toBool();
        alarm.nextOccurrence = query.value(11).toLongLong();
        alarm.lastOccurrenceKey = query.value(12).toString();
        alarm.soundPath = query.value(13).toString();
        alarm.command = readCommand(query, 14);
        alarm.commandError = query.value(19).toString();
        alarm.creationOrder = query.value(20).toLongLong();
        alarms.append(alarm);
    }
    return alarms;
}

QVector<Completion> Store::loadCompletions() const
{
    QVector<Completion> completions;
    QSqlQuery query(m_database);
    query.exec(QStringLiteral(
        "SELECT id,item_type,item_id,name,sound_path,command_enabled,command_target,command_arguments,"
        "command_working_directory,command_show_window,command_processed,created_at "
        "FROM completions ORDER BY created_at, id"));
    while (query.next()) {
        Completion completion;
        completion.id = query.value(0).toLongLong();
        completion.itemType = static_cast<ItemType>(query.value(1).toInt());
        completion.itemId = query.value(2).toLongLong();
        completion.name = query.value(3).toString();
        completion.soundPath = query.value(4).toString();
        completion.command = readCommand(query, 5);
        completion.isCommandProcessed = query.value(10).toBool();
        completion.createdAt = query.value(11).toLongLong();
        completions.append(completion);
    }
    return completions;
}

bool Store::saveTimer(Timer &timer) const
{
    QSqlQuery query(m_database);
    const bool isNew = timer.id == 0;
    query.prepare(isNew
        ? QStringLiteral("INSERT INTO timers(name,duration_seconds,remaining_seconds,deadline,state,sound_path,"
                         "command_enabled,command_target,command_arguments,command_working_directory,"
                         "command_show_window,command_error,creation_order) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?)")
        : QStringLiteral("UPDATE timers SET name=?,duration_seconds=?,remaining_seconds=?,deadline=?,state=?,"
                         "sound_path=?,command_enabled=?,command_target=?,command_arguments=?,"
                         "command_working_directory=?,command_show_window=?,command_error=?,creation_order=? "
                         "WHERE id=?"));
    query.addBindValue(text(timer.name));
    query.addBindValue(timer.durationSeconds);
    query.addBindValue(timer.remainingSeconds);
    query.addBindValue(timer.deadline);
    query.addBindValue(static_cast<int>(timer.state));
    query.addBindValue(text(timer.soundPath));
    bindCommand(query, timer.command);
    query.addBindValue(text(timer.commandError));
    query.addBindValue(timer.creationOrder);
    if (!isNew) {
        query.addBindValue(timer.id);
    }
    return finishSave(query, timer.id);
}

bool Store::saveAlarm(Alarm &alarm) const
{
    QSqlQuery query(m_database);
    const bool isNew = alarm.id == 0;
    query.prepare(isNew
        ? QStringLiteral("INSERT INTO alarms(name,hour,minute,second,mode,year,month,day,weekday_mask,enabled,"
                         "next_occurrence,last_occurrence_key,sound_path,command_enabled,command_target,"
                         "command_arguments,command_working_directory,command_show_window,command_error,"
                         "creation_order) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)")
        : QStringLiteral("UPDATE alarms SET name=?,hour=?,minute=?,second=?,mode=?,year=?,month=?,day=?,"
                         "weekday_mask=?,enabled=?,next_occurrence=?,last_occurrence_key=?,sound_path=?,"
                         "command_enabled=?,command_target=?,command_arguments=?,command_working_directory=?,"
                         "command_show_window=?,command_error=?,creation_order=? WHERE id=?"));
    query.addBindValue(text(alarm.name));
    query.addBindValue(alarm.hour);
    query.addBindValue(alarm.minute);
    query.addBindValue(alarm.second);
    query.addBindValue(static_cast<int>(alarm.mode));
    query.addBindValue(alarm.year);
    query.addBindValue(alarm.month);
    query.addBindValue(alarm.day);
    query.addBindValue(alarm.weekdayMask);
    query.addBindValue(alarm.isEnabled);
    query.addBindValue(alarm.nextOccurrence);
    query.addBindValue(text(alarm.lastOccurrenceKey));
    query.addBindValue(text(alarm.soundPath));
    bindCommand(query, alarm.command);
    query.addBindValue(text(alarm.commandError));
    query.addBindValue(alarm.creationOrder);
    if (!isNew) {
        query.addBindValue(alarm.id);
    }
    return finishSave(query, alarm.id);
}

bool Store::saveCompletion(Completion &completion) const
{
    QSqlQuery query(m_database);
    const bool isNew = completion.id == 0;
    query.prepare(isNew
        ? QStringLiteral("INSERT INTO completions(item_type,item_id,name,sound_path,command_enabled,"
                         "command_target,command_arguments,command_working_directory,command_show_window,"
                         "command_processed,created_at) VALUES(?,?,?,?,?,?,?,?,?,?,?)")
        : QStringLiteral("UPDATE completions SET item_type=?,item_id=?,name=?,sound_path=?,command_enabled=?,"
                         "command_target=?,command_arguments=?,command_working_directory=?,"
                         "command_show_window=?,command_processed=?,created_at=? WHERE id=?"));
    query.addBindValue(static_cast<int>(completion.itemType));
    query.addBindValue(completion.itemId);
    query.addBindValue(text(completion.name));
    query.addBindValue(text(completion.soundPath));
    bindCommand(query, completion.command);
    query.addBindValue(completion.isCommandProcessed);
    query.addBindValue(completion.createdAt);
    if (!isNew) {
        query.addBindValue(completion.id);
    }
    return finishSave(query, completion.id);
}

bool Store::deleteTimer(qint64 id) const
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM timers WHERE id=?"));
    query.addBindValue(id);
    return query.exec();
}

bool Store::deleteAlarm(qint64 id) const
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM alarms WHERE id=?"));
    query.addBindValue(id);
    return query.exec();
}

bool Store::deleteCompletion(qint64 id) const
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM completions WHERE id=?"));
    query.addBindValue(id);
    return query.exec();
}

bool Store::clearSchedulingData() const
{
    QSqlQuery query(m_database);
    return m_database.transaction() && query.exec(QStringLiteral("DELETE FROM timers"))
           && query.exec(QStringLiteral("DELETE FROM alarms"))
           && query.exec(QStringLiteral("DELETE FROM completions")) && m_database.commit();
}

qint64 Store::nextCreationOrder() const
{
    QSqlQuery query(m_database);
    query.exec(QStringLiteral(
        "SELECT MAX(m) FROM (SELECT MAX(creation_order) AS m FROM timers UNION ALL "
        "SELECT MAX(creation_order) FROM alarms)"));
    return query.next() ? query.value(0).toLongLong() + 1 : 1;
}

} // namespace timertool
