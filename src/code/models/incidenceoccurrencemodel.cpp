// Copyright (c) 2018 Michael Bohlender <michael.bohlender@kdemail.net>
// Copyright (c) 2018 Christian Mollekopf <mollekopf@kolabsys.com>
// Copyright (c) 2018 Rémi Nicole <minijackson@riseup.net>
// Copyright (c) 2021 Carl Schwan <carlschwan@kde.org>
// Copyright (c) 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "incidenceoccurrencemodel.h"
#include <QFutureWatcher>
#include <QtConcurrent>

#include "../calendarmanager.h"
#include "../filter.h"
#include <KCalendarCore/Event>
#include <KCalendarCore/OccurrenceIterator>
#include <KLocalizedString>
#include <QMetaEnum>
#include <QSet>
#include <QTimeZone>

IncidenceOccurrenceModel::IncidenceOccurrenceModel(QObject *parent)
    : QAbstractListModel(parent)
{
    m_resetThrottlingTimer.setSingleShot(true);
    QObject::connect(&m_resetThrottlingTimer, &QTimer::timeout, this, &IncidenceOccurrenceModel::resetFromSource);

    // Refresh whenever the calendar changes
    connect(CalendarManager::instance(), &CalendarManager::calendarChanged,
            this, &IncidenceOccurrenceModel::scheduleReset);
}

void IncidenceOccurrenceModel::setStart(const QDate &start)
{
    if (start == mStart) {
        return;
    }
    mStart = start;
    Q_EMIT startChanged();
    mEnd = mStart.addDays(mLength);
    scheduleReset();
}

QDate IncidenceOccurrenceModel::start() const
{
    return mStart;
}

void IncidenceOccurrenceModel::setLength(int length)
{
    if (mLength == length) {
        return;
    }
    mLength = length;
    Q_EMIT lengthChanged();
    mEnd = mStart.addDays(mLength);
    scheduleReset();
}

int IncidenceOccurrenceModel::length() const
{
    return mLength;
}

Filter *IncidenceOccurrenceModel::filter() const
{
    return mFilter;
}

void IncidenceOccurrenceModel::setFilter(Filter *filter)
{
    if (mFilter) disconnect(mFilter, nullptr, this, nullptr);
    mFilter = filter;
    if (mFilter) {
        connect(mFilter, &Filter::collectionIdsChanged, this, &IncidenceOccurrenceModel::scheduleReset);
        connect(mFilter, &Filter::nameChanged, this, &IncidenceOccurrenceModel::scheduleReset);
    }
    Q_EMIT filterChanged();
    scheduleReset();
}

bool IncidenceOccurrenceModel::loading() const
{
    return m_loading;
}

void IncidenceOccurrenceModel::setLoading(const bool loading)
{
    if (loading == m_loading) {
        return;
    }
    m_loading = loading;
    Q_EMIT loadingChanged();
}

int IncidenceOccurrenceModel::resetThrottleInterval() const
{
    return m_resetThrottleInterval;
}

void IncidenceOccurrenceModel::setResetThrottleInterval(const int resetThrottleInterval)
{
    if (resetThrottleInterval == m_resetThrottleInterval) {
        return;
    }
    m_resetThrottleInterval = resetThrottleInterval;
    Q_EMIT resetThrottleIntervalChanged();
}

void IncidenceOccurrenceModel::scheduleReset()
{
    ++m_occurrenceRevision;
    if (!m_resetThrottlingTimer.isActive()) {
        m_resetThrottlingTimer.start(m_resetThrottleInterval);
    }
}

void IncidenceOccurrenceModel::resetFromSource()
{
    const auto calendar = CalendarManager::instance()->calendar();
    if (!calendar) {
        return;
    }

    if (m_resetThrottlingTimer.isActive()) {
        scheduleReset();
        return;
    }

    setLoading(true);
    if (m_occurrenceRunning)
        return;
    m_occurrenceRunning = true;
    const auto revision = m_occurrenceRevision;
    const auto startDate = mStart;
    const auto endDate = mEnd;
    const auto timeZone = calendar->timeZone();
    KCalendarCore::Incidence::List snapshot;
    QHash<quintptr, KCalendarCore::Incidence::Ptr> originals;
    QHash<quintptr, QColor> colors;
    QSet<quintptr> allowed;
    for (const auto &incidence : calendar->incidences())
    {
        auto copy = KCalendarCore::Incidence::Ptr(incidence->clone());
        const auto key = quintptr(copy.data());
        originals.insert(key, incidence);
        colors.insert(key, CalendarManager::instance()->incidenceColor(incidence));
        if (incidencePassesFilter(incidence))
            allowed.insert(key);
        snapshot.append(copy);
    }
    auto *watcher = new QFutureWatcher<QVector<Occurrence>>(this);
    connect(watcher, &QFutureWatcher<QVector<Occurrence>>::finished, this, [this, watcher, revision, originals]() {
        auto occurrences = watcher->result();
        watcher->deleteLater();
        m_occurrenceRunning = false;
        if (revision != m_occurrenceRevision)
        {
            scheduleReset();
            return;
        }
        for (auto &occurrence : occurrences)
            occurrence.incidence = originals.value(quintptr(occurrence.incidence.data()));
        auto sameOccurrence = [](const Occurrence &a, const Occurrence &b) {
            return a.incidence == b.incidence && a.start == b.start && a.end == b.end
                && a.collectionId == b.collectionId && a.allDay == b.allDay;
        };
        int prefix = 0;
        while (prefix < m_incidences.size() && prefix < occurrences.size()
               && sameOccurrence(m_incidences.at(prefix), occurrences.at(prefix)))
            ++prefix;
        int suffix = 0;
        while (suffix < m_incidences.size() - prefix && suffix < occurrences.size() - prefix
               && sameOccurrence(m_incidences.at(m_incidences.size() - suffix - 1), occurrences.at(occurrences.size() - suffix - 1)))
            ++suffix;
        const int removed = m_incidences.size() - prefix - suffix;
        if (removed > 0)
        {
            beginRemoveRows({}, prefix, prefix + removed - 1);
            m_incidences.remove(prefix, removed);
            endRemoveRows();
        }
        const int added = occurrences.size() - prefix - suffix;
        if (added > 0)
        {
            beginInsertRows({}, prefix, prefix + added - 1);
            for (int i = 0; i < added; ++i)
                m_incidences.insert(prefix + i, occurrences.at(prefix + i));
            endInsertRows();
        }
        m_incidences = std::move(occurrences);
        if (!m_incidences.isEmpty())
            Q_EMIT dataChanged(index(0, 0), index(m_incidences.size() - 1, 0));
        setLoading(false);
    });
    watcher->setFuture(QtConcurrent::run([snapshot, timeZone, allowed, colors, startDate, endDate]() {
        auto calendar = QSharedPointer<KCalendarCore::MemoryCalendar>::create(timeZone);
        for (const auto &incidence : snapshot)
            calendar->addIncidence(incidence);
        QVector<Occurrence> occurrences;
        KCalendarCore::OccurrenceIterator occurrenceIterator(*calendar, QDateTime(startDate, {0, 0, 0}), QDateTime(endDate, {12, 59, 59}));
        QSet<QString> occurrenceKeys;

        while (occurrenceIterator.hasNext()) {
            occurrenceIterator.next();
            const auto incidence = occurrenceIterator.incidence();

            if (!allowed.contains(quintptr(incidence.data()))) {
                continue;
            }

            const auto occurrenceStartEnd = incidenceOccurrenceStartEnd(occurrenceIterator.occurrenceStartDate(), incidence);
            const auto occurrenceKey = incidence->customProperty("MauiCalendar", "CollectionId") + QLatin1Char(39) + incidence->uid() + QLatin1Char(39) + (incidence->allDay() ? occurrenceStartEnd.first.date().toString(Qt::ISODate) : QString::number(occurrenceStartEnd.first.toMSecsSinceEpoch()));
            if (occurrenceKeys.contains(occurrenceKey)) continue;
            occurrenceKeys.insert(occurrenceKey);
            const Occurrence occurrence{
                occurrenceStartEnd.first,
                occurrenceStartEnd.second,
                incidence,
                colors.value(quintptr(incidence.data())),
                incidence->customProperty("MauiCalendar", "CollectionId").toLongLong(),
                incidence->allDay(),
            };
            occurrences.append(occurrence);
        }

        for (const auto &incidence : calendar->incidences()) {
            const auto event = incidence.dynamicCast<KCalendarCore::Event>();
            if (!event || event->recurs() || event->hasRecurrenceId() || !allowed.contains(quintptr(incidence.data()))) {
                continue;
            }
            const auto [start, end] = incidenceOccurrenceStartEnd(event->dtStart(), incidence);
            const auto rangeStart = QDateTime(startDate, QTime(0, 0), QTimeZone::systemTimeZone());
            const auto rangeEnd = QDateTime(endDate, QTime(0, 0), QTimeZone::systemTimeZone());
            if (!start.isValid() || !end.isValid() || start.toTimeZone(QTimeZone::systemTimeZone()) >= rangeEnd
                || end.toTimeZone(QTimeZone::systemTimeZone()) <= rangeStart) {
                continue;
            }
            const auto occurrenceKey = event->customProperty("MauiCalendar", "CollectionId") + QLatin1Char(39) + event->uid() + QLatin1Char(39)
                + (event->allDay() ? start.date().toString(Qt::ISODate) : QString::number(start.toMSecsSinceEpoch()));
            if (occurrenceKeys.contains(occurrenceKey)) {
                continue;
            }
            occurrenceKeys.insert(occurrenceKey);
            occurrences.append(Occurrence{
                start,
                end,
                incidence,
                colors.value(quintptr(incidence.data())),
                incidence->customProperty("MauiCalendar", "CollectionId").toLongLong(),
                event->allDay(),
            });
        }

        return occurrences;
    }));
}

int IncidenceOccurrenceModel::rowCount(const QModelIndex &parent) const
{
    if (!parent.isValid()) {
        return m_incidences.size();
    }
    return 0;
}

QVariant IncidenceOccurrenceModel::data(const QModelIndex &idx, int role) const
{
    if (!hasIndex(idx.row(), idx.column())) {
        return {};
    }

    const auto occurrence = m_incidences.at(idx.row());
    const auto incidence = occurrence.incidence;

    switch (role) {
    case Summary:
        return incidence->summary();
    case Description:
        return incidence->description();
    case Location:
        return incidence->location();
    case StartTime:
        return occurrence.start;
    case EndTime:
        return occurrence.end;
    case Duration: {
        const KCalendarCore::Duration duration(occurrence.start, occurrence.end);
        return QVariant::fromValue(duration);
    }
    case DurationString: {
        const KCalendarCore::Duration duration(occurrence.start, occurrence.end);
        if (duration.asSeconds() == 0) {
            return QString();
        }
        return m_format.formatSpelloutDuration(duration.asSeconds() * 1000);
    }
    case Recurs:
        return incidence->recurs();
    case HasReminders:
        return incidence->alarms().length() > 0;
    case Priority:
        return incidence->priority();
    case Color:
        return occurrence.color;
    case CollectionId:
        return occurrence.collectionId;
    case AllDay:
        return occurrence.allDay;
    case TodoCompleted: {
        if (incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
            return false;
        }
        auto todo = incidence.staticCast<KCalendarCore::Todo>();
        return todo->isCompleted();
    }
    case IsOverdue: {
        if (incidence->type() != KCalendarCore::IncidenceBase::TypeTodo) {
            return false;
        }
        auto todo = incidence.staticCast<KCalendarCore::Todo>();
        return todo->isOverdue();
    }
    case IsReadOnly:
        return CalendarManager::instance()->isCollectionReadOnly(occurrence.collectionId);
    case IncidenceId:
        return incidence->uid();
    case IncidenceType:
        return incidence->type();
    case IncidenceTypeStr: {
        const auto type = incidence->typeStr();
        return incidence->type() == KCalendarCore::Incidence::TypeTodo ? i18n("Task") : type.isEmpty() ? QString() : i18n(type.constData());
    }
    case IncidenceTypeIcon:
        return incidence->iconName();
    case IncidencePtr:
        return QVariant::fromValue(incidence);
    case IncidenceOccurrence:
        return QVariant::fromValue(occurrence);
    default:
        qWarning() << "Unknown role for occurrence:" << QMetaEnum::fromType<Roles>().valueToKey(role);
        return {};
    }
}

QHash<int, QByteArray> IncidenceOccurrenceModel::roleNames() const
{
    return {
        {Summary, "summary"},
        {Description, "description"},
        {Location, "location"},
        {StartTime, "startTime"},
        {EndTime, "endTime"},
        {Duration, "duration"},
        {DurationString, "durationString"},
        {Recurs, "recurs"},
        {HasReminders, "hasReminders"},
        {Priority, "priority"},
        {Color, "color"},
        {CollectionId, "collectionId"},
        {AllDay, "allDay"},
        {TodoCompleted, "todoCompleted"},
        {IsOverdue, "isOverdue"},
        {IsReadOnly, "isReadOnly"},
        {IncidenceId, "incidenceId"},
        {IncidenceType, "incidenceType"},
        {IncidenceTypeStr, "incidenceTypeStr"},
        {IncidenceTypeIcon, "incidenceTypeIcon"},
        {IncidencePtr, "incidencePtr"},
        {IncidenceOccurrence, "incidenceOccurrence"},
    };
}

std::pair<QDateTime, QDateTime> IncidenceOccurrenceModel::incidenceOccurrenceStartEnd(const QDateTime &ocStart, const KCalendarCore::Incidence::Ptr &incidence)
{
    auto start = ocStart;
    const auto end = incidence->endDateForStart(start);

    if (incidence->type() == KCalendarCore::Incidence::IncidenceType::TypeTodo) {
        KCalendarCore::Todo::Ptr todo = incidence.staticCast<KCalendarCore::Todo>();
        if (!start.isValid()) {
            start = todo->dtDue();
        }
    }
    return {start, end};
}

uint IncidenceOccurrenceModel::incidenceOccurrenceHash(const QDateTime &ocStart, const QDateTime &ocEnd, const QString &incidenceUid)
{
    return qHash(ocStart) ^ qHash(ocEnd) ^ qHash(incidenceUid);
}

bool IncidenceOccurrenceModel::incidencePassesFilter(const KCalendarCore::Incidence::Ptr &incidence)
{
    if (!mFilter) {
        return true;
    }
    if (!mFilter->name().isEmpty() && !incidence->summary().contains(mFilter->name(), Qt::CaseInsensitive)) {
        return false;
    }
    auto collectionId = incidence->customProperty("MauiCalendar", "CollectionId");
    if (collectionId.isEmpty()) collectionId = QStringLiteral("0");
    if (mFilter->collectionIds().contains(collectionId)) {
        return false;
    }
    return true;
}
