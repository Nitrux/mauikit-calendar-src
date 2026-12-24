// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include <KCalendarCore/Attendee>
#include <KLocalizedString>
#include <QBitArray>
#include <QJSValue>
#include <QDebug>
#include <QTimeZone>
#include <incidencewrapper.h>
#include "calendarmanager.h"

namespace {

QByteArray incidenceTimeZoneId(const KCalendarCore::Incidence::Ptr &incidence)
{
    const auto stored = incidence->customProperty("MauiCalendar", "TimeZone");
    if (!stored.isEmpty()) return stored.toUtf8();
    const auto id = incidence->dtStart().timeZone().id();
    return id.isEmpty() ? QTimeZone::systemTimeZoneId() : id;
}

QDateTime incidenceDisplayDateTime(const KCalendarCore::Incidence::Ptr &incidence, const QDateTime &stored)
{
    if (!stored.isValid() || incidence->allDay()) return stored;
    const auto zoneId = incidenceTimeZoneId(incidence);
    if (zoneId == QByteArrayLiteral("Floating")) return stored.toLocalTime();
    const QTimeZone zone(zoneId);
    return zone.isValid() ? stored.toTimeZone(zone) : stored.toLocalTime();
}

QDateTime incidenceStoredDateTime(const KCalendarCore::Incidence::Ptr &incidence, const QDateTime &display)
{
    if (!display.isValid() || incidence->allDay()) return display;
    if (incidenceTimeZoneId(incidence) == QByteArrayLiteral("Floating")) return display.toLocalTime();
    return display.toUTC();
}

QDateTime incidenceWallDateTime(const IncidenceWrapper *wrapper, const QDate &date, const QTime &time)
{
    QDateTime result;
    const auto zoneId = wrapper->timeZone();
    if (zoneId == QByteArrayLiteral("Floating")) {
        result.setTimeZone(QTimeZone::systemTimeZone());
    } else {
        const QTimeZone zone(zoneId);
        if (zone.isValid()) result.setTimeZone(zone);
    }
    result.setDate(date);
    result.setTime(time);
    return result;
}

}

IncidenceWrapper::IncidenceWrapper(QObject *parent)
    : QObject(parent)
{
    connect(CalendarManager::instance(), &CalendarManager::calendarChanged, this, &IncidenceWrapper::resetChildIncidences);
    setNewEvent();
}

IncidenceWrapper::~IncidenceWrapper()
{
    cleanupChildIncidences();
}

void IncidenceWrapper::notifyDataChanged()
{
    Q_EMIT incidenceTypeChanged();
    Q_EMIT incidenceTypeStrChanged();
    Q_EMIT incidenceIconNameChanged();
    Q_EMIT collectionIdChanged();
    Q_EMIT itemColorChanged();
    Q_EMIT parentChanged();
    Q_EMIT parentIncidenceChanged();
    Q_EMIT childIncidencesChanged();
    Q_EMIT summaryChanged();
    Q_EMIT categoriesChanged();
    Q_EMIT descriptionChanged();
    Q_EMIT locationChanged();
    Q_EMIT incidenceStartChanged();
    Q_EMIT incidenceStartDateDisplayChanged();
    Q_EMIT incidenceStartTimeDisplayChanged();
    Q_EMIT incidenceEndChanged();
    Q_EMIT incidenceEndDateDisplayChanged();
    Q_EMIT incidenceEndTimeDisplayChanged();
    Q_EMIT timeZoneChanged();
    Q_EMIT startTimeZoneUTCOffsetMinsChanged();
    Q_EMIT endTimeZoneUTCOffsetMinsChanged();
    Q_EMIT durationChanged();
    Q_EMIT durationDisplayStringChanged();
    Q_EMIT allDayChanged();
    Q_EMIT eventStatusChanged();
    Q_EMIT attendeesChanged();
    Q_EMIT priorityChanged();
    Q_EMIT remindersChanged();
    Q_EMIT organizerChanged();
    Q_EMIT recurrenceDataChanged();
    Q_EMIT todoCompletedChanged();
    Q_EMIT todoCompletionDtChanged();
    Q_EMIT todoPercentCompleteChanged();
    Q_EMIT googleConferenceUrlChanged();
}

KCalendarCore::Incidence::Ptr IncidenceWrapper::incidencePtr() const
{
    return m_incidence;
}

KCalendarCore::Incidence::Ptr IncidenceWrapper::originalIncidencePtr()
{
    return m_originalIncidence;
}

int IncidenceWrapper::incidenceType() const
{
    return m_incidence->type();
}

QString IncidenceWrapper::incidenceTypeStr() const
{
    const auto type = m_incidence->typeStr();
    return m_incidence->type() == KCalendarCore::Incidence::TypeTodo ? i18n("Task") : type.isEmpty() ? QString() : i18n(type.constData());
}

QString IncidenceWrapper::incidenceIconName() const
{
    return m_incidence->iconName();
}

QString IncidenceWrapper::uid() const
{
    return m_incidence->uid();
}

qint64 IncidenceWrapper::collectionId() const
{
    const auto storedId = m_incidence->customProperty("MauiCalendar", "CollectionId");
    return storedId.isEmpty() ? m_collectionId : storedId.toLongLong();
}

void IncidenceWrapper::setCollectionId(qint64 collectionId)
{
    m_collectionId = collectionId;
    if (m_incidence) m_incidence->setCustomProperty("MauiCalendar", "CollectionId", QString::number(collectionId));
    Q_EMIT collectionIdChanged();
}

QString IncidenceWrapper::itemColor() const
{
    return m_incidence->customProperty("MauiCalendar", "Color");
}

void IncidenceWrapper::setItemColor(const QString &color)
{
    const QColor parsedColor(color);
    if (!color.isEmpty() && !parsedColor.isValid()) return;

    const auto storedColor = color.isEmpty() ? QString() : parsedColor.name(QColor::HexRgb);
    if (m_incidence->customProperty("MauiCalendar", "Color") == storedColor) return;
    m_incidence->setCustomProperty("MauiCalendar", "Color", storedColor);
    Q_EMIT itemColorChanged();
}

QString IncidenceWrapper::parent() const
{
    return m_incidence->relatedTo();
}

void IncidenceWrapper::setParent(QString parent)
{
    m_incidence->setRelatedTo(parent);
    updateParentIncidence();
    Q_EMIT parentChanged();
}

IncidenceWrapper *IncidenceWrapper::parentIncidence()
{
    updateParentIncidence();
    return m_parentIncidence.data();
}

QVariantList IncidenceWrapper::childIncidences()
{
    resetChildIncidences();
    return m_childIncidences;
}

QString IncidenceWrapper::summary() const
{
    return m_incidence->summary();
}

void IncidenceWrapper::setSummary(const QString &summary)
{
    m_incidence->setSummary(summary);
    Q_EMIT summaryChanged();
}

QStringList IncidenceWrapper::categories()
{
    return m_incidence->categories();
}

void IncidenceWrapper::setCategories(QStringList categories)
{
    m_incidence->setCategories(categories);
    Q_EMIT categoriesChanged();
}

QString IncidenceWrapper::description() const
{
    return m_incidence->description();
}

void IncidenceWrapper::setDescription(const QString &description)
{
    if (m_incidence->description() == description) {
        return;
    }
    m_incidence->setDescription(description);
    Q_EMIT descriptionChanged();
}

QString IncidenceWrapper::location() const
{
    return m_incidence->location();
}

void IncidenceWrapper::setLocation(const QString &location)
{
    m_incidence->setLocation(location);
    Q_EMIT locationChanged();
}

bool IncidenceWrapper::hasGeo() const
{
    return m_incidence->hasGeo();
}

float IncidenceWrapper::geoLatitude() const
{
    return m_incidence->geoLatitude();
}

float IncidenceWrapper::geoLongitude() const
{
    return m_incidence->geoLongitude();
}

QDateTime IncidenceWrapper::incidenceStart() const
{
    return incidenceDisplayDateTime(m_incidence, m_incidence->dtStart());
}

void IncidenceWrapper::setIncidenceStart(const QDateTime &incidenceStart, bool respectTimeZone)
{
    const auto oldStart = this->incidenceStart();
    const auto oldDuration = oldStart.secsTo(incidenceEnd());
    QDateTime displayStart = incidenceStart;
    if (respectTimeZone && timeZone() != QByteArrayLiteral("Floating")) {
        const QTimeZone zone(timeZone());
        if (zone.isValid()) displayStart = incidenceStart.toTimeZone(zone);
    } else if (!respectTimeZone) {
        displayStart = incidenceWallDateTime(this, incidenceStart.date(), incidenceStart.time());
    }
    m_incidence->setDtStart(incidenceStoredDateTime(m_incidence, displayStart));

    const auto newEnd = this->incidenceStart().addSecs(oldDuration);
    setIncidenceEnd(newEnd, true);

    Q_EMIT incidenceStartChanged();
    Q_EMIT incidenceStartDateDisplayChanged();
    Q_EMIT incidenceStartTimeDisplayChanged();
    Q_EMIT durationChanged();
    Q_EMIT durationDisplayStringChanged();
}

void IncidenceWrapper::setIncidenceStartDate(int day, int month, int year)
{
    QDate date;
    date.setDate(year, month, day);
    auto newStart = incidenceStart();
    newStart.setDate(date);
    setIncidenceStart(newStart, true);
}

void IncidenceWrapper::setIncidenceStartTime(int hours, int minutes)
{
    QTime time;
    time.setHMS(hours, minutes, 0);
    auto newStart = incidenceStart();
    newStart.setTime(time);
    setIncidenceStart(newStart, true);
}

QString IncidenceWrapper::incidenceStartDateDisplay() const
{
    return QLocale::system().toString(incidenceStart().date(), QStringLiteral("dd/MM/yyyy"));
}

QString IncidenceWrapper::incidenceStartTimeDisplay() const
{
    return QLocale::system().toString(incidenceStart().time(), QLocale::NarrowFormat);
}

QDateTime IncidenceWrapper::incidenceEnd() const
{
    if (m_incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeEvent) {
        KCalendarCore::Event::Ptr event = m_incidence.staticCast<KCalendarCore::Event>();
        return incidenceDisplayDateTime(m_incidence, event->dtEnd());
    } else if (m_incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeTodo) {
        KCalendarCore::Todo::Ptr todo = m_incidence.staticCast<KCalendarCore::Todo>();
        return incidenceDisplayDateTime(m_incidence, todo->dtDue());
    }
    return {};
}

void IncidenceWrapper::setIncidenceEnd(const QDateTime &incidenceEnd, bool respectTimeZone)
{
    QDateTime displayEnd = incidenceEnd;
    if (respectTimeZone && timeZone() != QByteArrayLiteral("Floating")) {
        const QTimeZone zone(timeZone());
        if (zone.isValid()) displayEnd = incidenceEnd.toTimeZone(zone);
    } else if (!respectTimeZone) {
        displayEnd = incidenceWallDateTime(this, incidenceEnd.date(), incidenceEnd.time());
    }
    const auto end = incidenceStoredDateTime(m_incidence, displayEnd);

    if (m_incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeEvent) {
        KCalendarCore::Event::Ptr event = m_incidence.staticCast<KCalendarCore::Event>();
        event->setDtEnd(end);
    } else if (m_incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeTodo) {
        KCalendarCore::Todo::Ptr todo = m_incidence.staticCast<KCalendarCore::Todo>();
        todo->setDtDue(end);
    } else {
        qWarning() << "Unknown incidence type";
    }
    Q_EMIT incidenceEndChanged();
    Q_EMIT incidenceEndDateDisplayChanged();
    Q_EMIT incidenceEndTimeDisplayChanged();
    Q_EMIT durationChanged();
    Q_EMIT durationDisplayStringChanged();
}

void IncidenceWrapper::setIncidenceEndDate(int day, int month, int year)
{
    QDate date;
    date.setDate(year, month, day);
    auto newEnd = incidenceEnd();
    newEnd.setDate(date);
    setIncidenceEnd(newEnd, true);
}

void IncidenceWrapper::setIncidenceEndTime(int hours, int minutes)
{
    QTime time;
    time.setHMS(hours, minutes, 0);
    auto newEnd = incidenceEnd();
    newEnd.setTime(time);
    setIncidenceEnd(newEnd, true);
}

QString IncidenceWrapper::incidenceEndDateDisplay() const
{
    return QLocale::system().toString(incidenceEnd().date(), QStringLiteral("dd/MM/yyyy"));
}

QString IncidenceWrapper::incidenceEndTimeDisplay() const
{
    return QLocale::system().toString(incidenceEnd().time(), QLocale::NarrowFormat);
}

void IncidenceWrapper::setIncidenceTimeToNearestQuarterHour(bool setStartTime, bool setEndTime)
{
    const int now = QDateTime::currentSecsSinceEpoch();
    const int quarterHourInSecs = 15 * 60;
    const int secsToSet = now + (quarterHourInSecs - now % quarterHourInSecs);
    QDateTime startTime = QDateTime::currentDateTime();
    startTime.setSecsSinceEpoch(secsToSet);
    if (setStartTime) {
        setIncidenceStart(startTime, true);
    }
    if (setEndTime) {
        setIncidenceEnd(startTime.addSecs(3600), true);
    }
}

QByteArray IncidenceWrapper::timeZone() const
{
    const auto storedTimeZone = m_incidence->customProperty("MauiCalendar", "TimeZone");
    return storedTimeZone.isEmpty() ? incidenceEnd().timeZone().id() : storedTimeZone.toUtf8();
}

void IncidenceWrapper::setTimeZone(const QByteArray &timeZone)
{
    const bool floating = timeZone == QByteArrayLiteral("Floating");
    const auto zone = floating ? QTimeZone::systemTimeZone() : QTimeZone(timeZone);
    if (!floating && !zone.isValid()) return;

    QDateTime start(incidenceStart());
    QDateTime end(incidenceEnd());
    m_incidence->setCustomProperty("MauiCalendar", "TimeZone", QString::fromUtf8(timeZone));
    if (start.isValid()) {
        if (floating) start = QDateTime(start.date(), start.time(), QTimeZone::systemTimeZone());
        else start = start.toTimeZone(zone);
        setIncidenceStart(start, true);
    }
    if (end.isValid()) {
        if (floating) end = QDateTime(end.date(), end.time(), QTimeZone::systemTimeZone());
        else end = end.toTimeZone(zone);
        setIncidenceEnd(end, true);
    }
    Q_EMIT timeZoneChanged();
    Q_EMIT startTimeZoneUTCOffsetMinsChanged();
    Q_EMIT endTimeZoneUTCOffsetMinsChanged();
}

int IncidenceWrapper::startTimeZoneUTCOffsetMins()
{
    const auto zone = timeZone();
    return zone == QByteArrayLiteral("Floating") ? 0 : QTimeZone(zone).offsetFromUtc(incidenceStart());
}

int IncidenceWrapper::endTimeZoneUTCOffsetMins()
{
    const auto zone = timeZone();
    return zone == QByteArrayLiteral("Floating") ? 0 : QTimeZone(zone).offsetFromUtc(incidenceEnd());
}

KCalendarCore::Duration IncidenceWrapper::duration() const
{
    return m_incidence->duration();
}

static QString formatSpelloutDuration(const KCalendarCore::Duration &duration, const KFormat &format, bool allDay)
{
    if (duration.asSeconds() == 0) {
        return QString();
    } else {
        if (allDay) {
            return format.formatSpelloutDuration(duration.asSeconds() * 1000 + 24 * 60 * 60 * 1000);
        } else {
            return format.formatSpelloutDuration(duration.asSeconds() * 1000);
        }
    }
}

QString IncidenceWrapper::durationDisplayString() const
{
    return formatSpelloutDuration(duration(), m_format, allDay());
}

bool IncidenceWrapper::allDay() const
{
    return m_incidence->allDay();
}

void IncidenceWrapper::setAllDay(bool allDay)
{
    const bool eventChanged = incidenceType() == TypeEvent && this->allDay() != allDay;
    if (eventChanged && allDay) {
        // Capture both displayed dates before all-day mode bypasses time zone conversion.
        const auto start = incidenceStart();
        const auto end = incidenceEnd();
        auto event = m_incidence.staticCast<KCalendarCore::Event>();
        if (start.isValid()) event->setDtStart(start.date().startOfDay(start.timeZone()));
        if (end.isValid()) event->setDtEnd(end.date().startOfDay(end.timeZone()));
    }
    m_incidence->setAllDay(allDay);
    if (eventChanged) {
        Q_EMIT incidenceStartChanged();
        Q_EMIT incidenceStartDateDisplayChanged();
        Q_EMIT incidenceStartTimeDisplayChanged();
        Q_EMIT incidenceEndChanged();
        Q_EMIT incidenceEndDateDisplayChanged();
        Q_EMIT incidenceEndTimeDisplayChanged();
        Q_EMIT durationChanged();
        Q_EMIT durationDisplayStringChanged();
    }
    Q_EMIT allDayChanged();
}

int IncidenceWrapper::eventStatus() const
{
    return static_cast<int>(m_incidence->status());
}

void IncidenceWrapper::setEventStatus(int status)
{
    const auto incidenceStatus = static_cast<KCalendarCore::Incidence::Status>(status);
    if (m_incidence->status() == incidenceStatus) return;
    m_incidence->setStatus(incidenceStatus);
    Q_EMIT eventStatusChanged();
}

QVariantList IncidenceWrapper::attendees() const
{
    QVariantList result;
    const auto incidenceAttendees = m_incidence->attendees();
    result.reserve(incidenceAttendees.size());
    for (const auto &attendee : incidenceAttendees) {
        result.append(QVariantMap {
            {QStringLiteral("name"), attendee.name()},
            {QStringLiteral("fullName"), attendee.fullName()},
            {QStringLiteral("email"), attendee.email()},
            {QStringLiteral("role"), attendee.role() == KCalendarCore::Attendee::Role::ReqParticipant ? QStringLiteral("required") : attendee.role() == KCalendarCore::Attendee::Role::OptParticipant ? QStringLiteral("optional") : attendee.role() == KCalendarCore::Attendee::Role::NonParticipant ? QStringLiteral("nonparticipant") : QStringLiteral("chair")},
            {QStringLiteral("status"), attendee.status() == KCalendarCore::Attendee::PartStat::Accepted ? QStringLiteral("Accepted") : attendee.status() == KCalendarCore::Attendee::PartStat::Tentative ? QStringLiteral("Tentative") : attendee.status() == KCalendarCore::Attendee::PartStat::Declined ? QStringLiteral("Declined") : QStringLiteral("Needs action")}
        });
    }
    return result;
}

void IncidenceWrapper::addAttendee(const QString &name, const QString &email)
{
    const auto normalizedEmail = email.trimmed();
    if (normalizedEmail.isEmpty()) return;
    const auto normalizedName = name.trimmed().isEmpty() ? normalizedEmail : name.trimmed();
    for (const auto &attendee : m_incidence->attendees()) {
        if (attendee.email().compare(normalizedEmail, Qt::CaseInsensitive) == 0) return;
    }
    m_incidence->addAttendee(KCalendarCore::Attendee(normalizedName, normalizedEmail, true));
    Q_EMIT attendeesChanged();
}

void IncidenceWrapper::setAttendeeRole(int index, const QString &role)
{
    auto incidenceAttendees = m_incidence->attendees();
    if (index < 0 || index >= incidenceAttendees.size()) return;
    KCalendarCore::Attendee::Role attendeeRole = KCalendarCore::Attendee::Role::ReqParticipant;
    if (role == QStringLiteral("optional")) attendeeRole = KCalendarCore::Attendee::Role::OptParticipant;
    else if (role == QStringLiteral("nonparticipant")) attendeeRole = KCalendarCore::Attendee::Role::NonParticipant;
    else if (role == QStringLiteral("chair")) attendeeRole = KCalendarCore::Attendee::Role::Chair;
    incidenceAttendees[index].setRole(attendeeRole);
    m_incidence->clearAttendees();
    for (const auto &attendee : incidenceAttendees) m_incidence->addAttendee(attendee);
    Q_EMIT attendeesChanged();
}

void IncidenceWrapper::removeAttendee(int index)
{
    auto incidenceAttendees = m_incidence->attendees();
    if (index < 0 || index >= incidenceAttendees.size()) return;
    incidenceAttendees.removeAt(index);
    m_incidence->clearAttendees();
    for (const auto &attendee : incidenceAttendees) m_incidence->addAttendee(attendee);
    Q_EMIT attendeesChanged();
}

int IncidenceWrapper::priority() const
{
    return m_incidence->priority();
}

void IncidenceWrapper::setPriority(int priority)
{
    m_incidence->setPriority(priority);
    Q_EMIT priorityChanged();
}

bool IncidenceWrapper::hasReminders() const
{
    return !m_incidence->alarms().isEmpty();
}

int IncidenceWrapper::reminderMinutes() const
{
    const auto alarms = m_incidence->alarms();
    if (alarms.isEmpty()) {
        return 0;
    }
    return qMax(0, static_cast<int>(-alarms.constFirst()->startOffset().asSeconds() / 60));
}

QVariantList IncidenceWrapper::reminders() const
{
    QVariantList result;
    for (const auto &alarm : m_incidence->alarms()) {
        const auto time = alarm->time();
        const auto displayTime = time.isValid() ? incidenceDisplayDateTime(m_incidence, time) : time;
        result.append(QVariantMap {
            {QStringLiteral("absolute"), time.isValid()},
            {QStringLiteral("time"), displayTime},
            {QStringLiteral("minutes"), qMax(0, static_cast<int>(-alarm->startOffset().asSeconds() / 60))},
            {QStringLiteral("type"), static_cast<int>(alarm->type())},
        });
    }
    return result;
}

KCalendarCore::Recurrence *IncidenceWrapper::recurrence() const
{
    return m_incidence->recurrence();
}

QVariantMap IncidenceWrapper::recurrenceData()
{
    QBitArray weekDaysBits = m_incidence->recurrence()->days();
    QVector<bool> weekDaysBools(7);
    for (int i = 0; i < weekDaysBits.size(); i++) {
        weekDaysBools[i] = weekDaysBits[i];
    }

    QVariantList monthPositions;
    const auto monthPositionsToConvert = m_incidence->recurrence()->monthPositions();
    for (const auto &pos : monthPositionsToConvert) {
        QVariantMap positionToAdd;
        positionToAdd[QStringLiteral("day")] = pos.day();
        positionToAdd[QStringLiteral("pos")] = pos.pos();
        monthPositions.append(positionToAdd);
    }

    return QVariantMap{
        {QStringLiteral("weekdays"), QVariant::fromValue(weekDaysBools)},
        {QStringLiteral("duration"), m_incidence->recurrence()->duration()},
        {QStringLiteral("frequency"), m_incidence->recurrence()->frequency()},
        {QStringLiteral("startDateTime"), m_incidence->recurrence()->startDateTime()},
        {QStringLiteral("startDateTimeDisplay"), QLocale::system().toString(m_incidence->recurrence()->startDateTime(), QLocale::NarrowFormat)},
        {QStringLiteral("endDateTime"), m_incidence->recurrence()->endDateTime()},
        {QStringLiteral("endDateTimeDisplay"), QLocale::system().toString(m_incidence->recurrence()->endDateTime(), QLocale::NarrowFormat)},
        {QStringLiteral("allDay"), m_incidence->recurrence()->allDay()},
        {QStringLiteral("type"), m_incidence->recurrence()->recurrenceType()},
        {QStringLiteral("monthDays"), QVariant::fromValue(m_incidence->recurrence()->monthDays())},
        {QStringLiteral("monthPositions"), monthPositions},
        {QStringLiteral("yearDays"), QVariant::fromValue(m_incidence->recurrence()->yearDays())},
        {QStringLiteral("yearDates"), QVariant::fromValue(m_incidence->recurrence()->yearDates())},
        {QStringLiteral("yearMonths"), QVariant::fromValue(m_incidence->recurrence()->yearMonths())},
    };
}

void IncidenceWrapper::setRecurrenceDataItem(const QString &key, const QVariant &value)
{
    QVariantMap map = recurrenceData();
    if (map.contains(key)) {
        if (key == QStringLiteral("weekdays") && value.canConvert<QJSValue>()) {
            auto jsval = value.value<QJSValue>();
            if (!jsval.isArray()) {
                return;
            }
            const auto vlist = jsval.toVariant().value<QVariantList>();
            QBitArray days(7);
            for (int i = 0; i < qMin(7, vlist.size()); ++i) days.setBit(i, vlist.at(i).toBool());
            KCalendarCore::RecurrenceRule *rrule = m_incidence->recurrence()->defaultRRule();
            QList<KCalendarCore::RecurrenceRule::WDayPos> positions;
            for (int i = 0; i < 7; ++i) {
                if (days.testBit(i)) {
                    KCalendarCore::RecurrenceRule::WDayPos p(0, i + 1);
                    positions.append(p);
                }
            }
            rrule->setByDays(positions);
            m_incidence->recurrence()->updated();
        } else if (key == QStringLiteral("duration")) {
            m_incidence->recurrence()->setDuration(value.toInt());
        } else if (key == QStringLiteral("frequency")) {
            m_incidence->recurrence()->setFrequency(value.toInt());
        } else if ((key == QStringLiteral("startDateTime") || key == QStringLiteral("endDateTime")) && value.toDateTime().isValid()) {
            auto dt = value.toDateTime();
            QDateTime adjustedDt;
            adjustedDt.setTimeZone(incidenceEnd().timeZone());
            adjustedDt.setDate(dt.date());
            adjustedDt.setTime(dt.time());
            if (key == QStringLiteral("startDateTime")) {
                m_incidence->recurrence()->setStartDateTime(adjustedDt, false);
            } else if (key == QStringLiteral("endDateTime")) {
                m_incidence->recurrence()->setEndDateTime(adjustedDt);
            }
        } else if (key == QStringLiteral("allDay")) {
            m_incidence->recurrence()->setAllDay(value.toBool());
        } else if (key == QStringLiteral("monthDays") && value.canConvert<QList<int>>()) {
            m_incidence->recurrence()->setMonthlyDate(value.value<QList<int>>());
        } else if (key == QStringLiteral("yearDays") && value.canConvert<QList<int>>()) {
            m_incidence->recurrence()->setYearlyDay(value.value<QList<int>>());
        } else if (key == QStringLiteral("yearDates") && value.canConvert<QList<int>>()) {
            m_incidence->recurrence()->setYearlyDate(value.value<QList<int>>());
        } else if (key == QStringLiteral("yearMonths") && value.canConvert<QList<int>>()) {
            m_incidence->recurrence()->setYearlyMonth(value.value<QList<int>>());
        } else if (key == QStringLiteral("monthPositions") && value.canConvert<QList<QVariantMap>>()) {
            QList<KCalendarCore::RecurrenceRule::WDayPos> newMonthPositions;
            const auto values = value.value<QList<QVariantMap>>();
            for (const auto &pos : values) {
                KCalendarCore::RecurrenceRule::WDayPos newPos;
                newPos.setDay(pos[QStringLiteral("day")].toInt());
                newPos.setPos(pos[QStringLiteral("pos")].toInt());
                newMonthPositions.append(newPos);
            }
            m_incidence->recurrence()->setMonthlyPos(newMonthPositions);
        }
    }
    Q_EMIT recurrenceDataChanged();
}

QString IncidenceWrapper::googleConferenceUrl()
{
    return m_incidence->customProperty("LIBKGAPI", "EventHangoutLink");
}

QVariantMap IncidenceWrapper::organizer()
{
    auto organizerPerson = m_incidence->organizer();
    return QVariantMap{
        {QStringLiteral("name"), organizerPerson.name()},
        {QStringLiteral("email"), organizerPerson.email()},
        {QStringLiteral("fullName"), organizerPerson.fullName()},
    };
}

bool IncidenceWrapper::todoCompleted()
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return false;
    }
    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    return todo->isCompleted();
}

void IncidenceWrapper::setTodoCompleted(bool completed)
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return;
    }
    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    todo->setCompleted(completed);
    Q_EMIT todoCompletionDtChanged();
    Q_EMIT todoPercentCompleteChanged();
    Q_EMIT incidenceIconNameChanged();
    Q_EMIT todoCompletedChanged();
}

QDateTime IncidenceWrapper::todoCompletionDt()
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return {};
    }
    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    return todo->completed();
}

int IncidenceWrapper::todoPercentComplete()
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return 0;
    }
    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    return todo->percentComplete();
}

void IncidenceWrapper::setTodoPercentComplete(int todoPercentComplete)
{
    if (m_incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
        return;
    }
    auto todo = m_incidence.staticCast<KCalendarCore::Todo>();
    todo->setPercentComplete(todoPercentComplete);
    Q_EMIT todoPercentCompleteChanged();
    if (todoPercentComplete < 100 && todoCompleted()) {
        setTodoCompleted(false);
    }
    Q_EMIT todoCompletedChanged();
}

void IncidenceWrapper::triggerEditMode()
{
    KCalendarCore::Incidence::Ptr clonedPtr(m_incidence->clone());
    setIncidencePtr(clonedPtr);
}

static int nearestQuarterHour(int secsSinceEpoch)
{
    const int quarterHourInSecs = 60 * 15;
    return secsSinceEpoch + (quarterHourInSecs - secsSinceEpoch % quarterHourInSecs);
}

void IncidenceWrapper::setNewEvent()
{
    m_collectionId = 0;
    auto event = KCalendarCore::Event::Ptr(new KCalendarCore::Event);
    event->setAllDay(false);
    QDateTime start;
    start.setSecsSinceEpoch(nearestQuarterHour(QDateTime::currentSecsSinceEpoch()));
    event->setCustomProperty("MauiCalendar", "TimeZone", QString::fromUtf8(QTimeZone::systemTimeZoneId()));
    event->setDtStart(start.toUTC());
    event->setDtEnd(start.addSecs(60 * 60).toUTC());

    KCalendarCore::Alarm::Ptr alarm(new KCalendarCore::Alarm(event.get()));
    alarm->setEnabled(true);
    alarm->setType(KCalendarCore::Alarm::Display);
    alarm->setStartOffset(-1 * 15 * 60); // 15 minutes
    event->addAlarm(alarm);

    setNewIncidence(event);
}

void IncidenceWrapper::setNewTodo()
{
    auto todo = KCalendarCore::Todo::Ptr(new KCalendarCore::Todo);
    setNewIncidence(todo);
}

void IncidenceWrapper::setNewIncidence(KCalendarCore::Incidence::Ptr incidence)
{
    incidence->setCustomProperty("MauiCalendar", "CollectionId", QString::number(m_collectionId));
    setIncidencePtr(incidence);
}

void IncidenceWrapper::setIncidencePtr(KCalendarCore::Incidence::Ptr incidencePtr)
{
    m_incidence = incidencePtr;
    const auto storedCollectionId = m_incidence->customProperty("MauiCalendar", "CollectionId");
    m_collectionId = storedCollectionId.isEmpty() ? 0 : storedCollectionId.toLongLong();
    m_originalIncidence = KCalendarCore::Incidence::Ptr(incidencePtr->clone());
    Q_EMIT incidencePtrChanged(incidencePtr);
    Q_EMIT originalIncidencePtrChanged();
    notifyDataChanged();
}

void IncidenceWrapper::updateParentIncidence()
{
    if (!m_incidence) {
        return;
    }
    if (!parent().isEmpty() && (!m_parentIncidence || m_parentIncidence->uid() != parent())) {
        const auto parentInc = CalendarManager::instance()->calendar()->incidence(parent());
        if (parentInc) {
            m_parentIncidence.reset(new IncidenceWrapper);
            m_parentIncidence->setIncidencePtr(parentInc);
        }
        Q_EMIT parentIncidenceChanged();
    }
}

void IncidenceWrapper::resetChildIncidences()
{
    cleanupChildIncidences();
    if (!m_incidence) {
        return;
    }
    const auto incidences = CalendarManager::instance()->childIncidences(uid());
    QVariantList wrappedIncidences;
    for (const auto &incidence : incidences) {
        const auto wrappedIncidence = new IncidenceWrapper;
        wrappedIncidence->setIncidencePtr(incidence);
        wrappedIncidences.append(QVariant::fromValue(wrappedIncidence));
    }
    m_childIncidences = wrappedIncidences;
    Q_EMIT childIncidencesChanged();
}

void IncidenceWrapper::cleanupChildIncidences()
{
    while (!m_childIncidences.isEmpty()) {
        const auto incidence = m_childIncidences.takeFirst();
        const auto incidencePtr = incidence.value<IncidenceWrapper *>();
        delete incidencePtr;
    }
}

void IncidenceWrapper::addAlarms(KCalendarCore::Alarm::List alarms)
{
    for (int i = 0; i < alarms.size(); i++) {
        m_incidence->addAlarm(alarms[i]);
    }
    Q_EMIT remindersChanged();
}

void IncidenceWrapper::setReminderMinutes(int minutes)
{
    clearReminders();
    if (minutes > 0) addReminderMinutes(minutes);
}

void IncidenceWrapper::addReminderMinutes(int minutes)
{
    if (minutes < 0) return;
    KCalendarCore::Alarm::Ptr alarm(new KCalendarCore::Alarm(m_incidence.get()));
    alarm->setEnabled(true);
    alarm->setType(KCalendarCore::Alarm::Display);
    alarm->setText(m_incidence->summary());
    alarm->setStartOffset(KCalendarCore::Duration(-minutes * 60));
    m_incidence->addAlarm(alarm);
    Q_EMIT remindersChanged();
}

void IncidenceWrapper::setReminderMinutesAt(int index, int minutes)
{
    if (index < 0 || index >= m_incidence->alarms().size() || minutes < 0) return;
    const auto alarm = m_incidence->alarms().at(index);
    alarm->setEnabled(true);
    alarm->setType(KCalendarCore::Alarm::Display);
    alarm->setTime(QDateTime());
    alarm->setStartOffset(KCalendarCore::Duration(-minutes * 60));
    Q_EMIT remindersChanged();
}

void IncidenceWrapper::setReminderTimeAt(int index, const QDateTime &time)
{
    if (index < 0 || index >= m_incidence->alarms().size() || !time.isValid()) return;
    const auto alarm = m_incidence->alarms().at(index);
    alarm->setEnabled(true);
    alarm->setType(KCalendarCore::Alarm::Display);
    const auto wallTime = incidenceWallDateTime(this, time.date(), time.time());
    alarm->setTime(incidenceStoredDateTime(m_incidence, wallTime));
    alarm->setStartOffset(KCalendarCore::Duration(0));
    Q_EMIT remindersChanged();
}

void IncidenceWrapper::removeReminderAt(int index)
{
    if (index < 0 || index >= m_incidence->alarms().size()) return;
    m_incidence->removeAlarm(m_incidence->alarms().at(index));
    Q_EMIT remindersChanged();
}

void IncidenceWrapper::clearReminders()
{
    const auto alarms = m_incidence->alarms();
    for (const auto &alarm : alarms) {
        m_incidence->removeAlarm(alarm);
    }
    Q_EMIT remindersChanged();
}

void IncidenceWrapper::setRegularRecurrence(IncidenceWrapper::RecurrenceIntervals interval, int freq)
{
    switch (interval) {
    case Daily:
        m_incidence->recurrence()->setDaily(freq);
        Q_EMIT recurrenceDataChanged();
        return;
    case Weekly:
        m_incidence->recurrence()->setWeekly(freq);
        Q_EMIT recurrenceDataChanged();
        return;
    case Monthly:
        m_incidence->recurrence()->setMonthly(freq);
        Q_EMIT recurrenceDataChanged();
        return;
    case Yearly:
        m_incidence->recurrence()->setYearly(freq);
        Q_EMIT recurrenceDataChanged();
        return;
    default:
        qWarning() << "Unknown interval for recurrence" << interval;
        return;
    }
}

void IncidenceWrapper::setMonthlyPosRecurrence(short pos, int day)
{
    QBitArray daysBitArray(7);
    daysBitArray[day] = 1;
    m_incidence->recurrence()->addMonthlyPos(pos, daysBitArray);
}

void IncidenceWrapper::setMonthlyPositionRecurrence(int position, int weekday)
{
    if (weekday < 0 || weekday > 6) return;
    if (position == 0) position = 1;
    QList<KCalendarCore::RecurrenceRule::WDayPos> positions;
    positions.append(KCalendarCore::RecurrenceRule::WDayPos(position, weekday + 1));
    m_incidence->recurrence()->setMonthlyDate({});
    m_incidence->recurrence()->setMonthlyPos(positions);
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::setRecurrenceOccurrences(int occurrences)
{
    m_incidence->recurrence()->setEndDateTime({});
    m_incidence->recurrence()->setDuration(qMax(1, occurrences));
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::setRecurrenceEndDate(const QDate &date)
{
    if (!date.isValid()) return;
    m_incidence->recurrence()->setDuration(0);
    m_incidence->recurrence()->setEndDate(date);
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::clearRecurrenceEnd()
{
    m_incidence->recurrence()->setDuration(-1);
    m_incidence->recurrence()->setEndDateTime({});
    Q_EMIT recurrenceDataChanged();
}

void IncidenceWrapper::clearRecurrences()
{
    m_incidence->recurrence()->clear();
    Q_EMIT recurrenceDataChanged();
}

#ifndef UNITY_CMAKE_SUPPORT
Q_DECLARE_METATYPE(KCalendarCore::Incidence::Ptr)
#endif
