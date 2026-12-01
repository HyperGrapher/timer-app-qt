#pragma once

#include <optional>

#include <QString>

#include "core/Domain.h"

namespace timertool {

// Next time the alarm fires strictly after "now", or nullopt when it never will
// (disabled, past specific date, invalid date, no weekday selected).
//
// Local-time rules: a time inside a daylight-saving gap fires at the first valid local time
// afterwards; a repeated time fires on its first occurrence.
[[nodiscard]] std::optional<EpochMillis> calculateNextOccurrence(const Alarm &alarm, EpochMillis now);

// Local wall-clock text of an occurrence ("2026-03-08T02:30:00"). Equal keys mean the same
// scheduled occurrence, which is how a clock rollback cannot fire an alarm twice.
[[nodiscard]] QString makeOccurrenceKey(EpochMillis epochMillis);

[[nodiscard]] QString alarmRecurrenceSummary(const Alarm &alarm);

// Remaining whole seconds, rounded up so a countdown never shows completion early.
[[nodiscard]] qint64 timerRemainingSeconds(const Timer &timer, EpochMillis now);

[[nodiscard]] QString formatDuration(qint64 totalSeconds);
// "HH:MM:SS.hh" from milliseconds (stopwatch).
[[nodiscard]] QString formatStopwatch(qint64 elapsedMillis);

// "Timer", "Timer 2", ... where existingCount is how many items of that type exist.
[[nodiscard]] QString defaultItemName(ItemType type, int existingCount);

} // namespace timertool
