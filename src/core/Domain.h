#pragma once

#include <QDate>
#include <QString>
#include <QtGlobal>

namespace timertool {

using EpochMillis = qint64;

enum class ItemType { Timer, Alarm };
enum class TimerState { Running = 0, Paused = 1, Completed = 2 };
enum class AlarmMode { NextOccurrence = 0, SpecificDate = 1, SelectedWeekdays = 2 };

constexpr int kMaxTimerSeconds = 99 * 3600 + 59 * 60 + 59;
constexpr int kMaxNameLength = 80;

struct CommandConfig
{
    bool isEnabled = false;
    QString target;
    QString arguments;
    QString workingDirectory;
    bool shouldShowWindow = false;
};

struct Timer
{
    qint64 id = 0;
    QString name;
    qint64 durationSeconds = 0;
    qint64 remainingSeconds = 0; // exact value while paused
    EpochMillis deadline = 0;    // wall-clock deadline while running (used for restart recovery)
    TimerState state = TimerState::Running;
    QString soundPath;
    CommandConfig command;
    QString commandError;
    qint64 creationOrder = 0;
};

struct Alarm
{
    qint64 id = 0;
    QString name;
    int hour = 0;
    int minute = 0;
    int second = 0;
    AlarmMode mode = AlarmMode::NextOccurrence;
    int year = 0;
    int month = 0;
    int day = 0;
    unsigned weekdayMask = 0; // bit 0 = Sunday ... bit 6 = Saturday
    bool isEnabled = true;
    EpochMillis nextOccurrence = 0;
    QString lastOccurrenceKey;
    QString soundPath;
    CommandConfig command;
    QString commandError;
    qint64 creationOrder = 0;
};

struct Completion
{
    qint64 id = 0;
    ItemType itemType = ItemType::Timer;
    qint64 itemId = 0;
    QString name;
    QString soundPath;
    CommandConfig command;
    bool isCommandProcessed = false;
    EpochMillis createdAt = 0;
};

} // namespace timertool
