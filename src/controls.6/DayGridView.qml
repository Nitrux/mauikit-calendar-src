// Copyright (C) 2018 Michael Bohlender, <bohlender@kolabsys.com>
// Copyright (C) 2018 Christian Mollekopf, <mollekopf@kolabsys.com>
// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.mauikit.controls as Maui

import org.mauikit.calendar 1.0 as MauiCalendar
import "dateutils.js" as DateUtils
import "labelutils.js" as LabelUtils

/**
 *  QtQuick.Controls.Pane
 *  Displays a configurable grid of calendar days and their incidences.
 *
 * The grid begins at startDate and contains daysToShow cells arranged in
 * daysPerRow columns. Applications provide dayHeaderDelegate and optionally
 * weekHeaderDelegate, and receive dateClicked or dateDoubleClicked when a day
 * is activated.
 */
QQC2.Pane
{
    id: root

    property var openOccurrence
    property var model

    MauiCalendar.IncidenceOccurrenceModel
    {
        id: monthOccurrences
        start: root.startDate
        length: root.daysToShow
        filter: MauiCalendar.Filter
    }

    MauiCalendar.MultiDayIncidenceModel
    {
        id: multiDayLayout
        model: monthOccurrences
        periodLength: root.daysPerRow
        filters: MauiCalendar.MultiDayIncidenceModel.AllDayOnly | MauiCalendar.MultiDayIncidenceModel.MultiDayOnly
    }

    property int daysToShow: daysPerRow * 6
    property int daysPerRow: 7
    property double weekHeaderWidth: root.showWeekNumbers ? Maui.Style.units.gridUnit * 1.5 : 0
    property date currentDate
    property date selectedDate

    property int currentDay: currentDate ? currentDate.getDate() : null
    property int currentMonth: currentDate ? currentDate.getMonth() : null
    property int currentYear: currentDate ? currentDate.getFullYear() : null

    property date startDate
    
    property bool paintGrid: true
    property bool showDayIndicator: true
    property bool showDayHeaders: true
    property bool dayCards: false

    property Component dayHeaderDelegate
    property Component weekHeaderDelegate

    property int month
    property alias bgLoader: backgroundLoader.item
    property bool isCurrentView: true
    property bool dragDropEnabled: true
    property bool showWeekNumbers : false

    //Internal
    property int numberOfLinesShown: 0
    property int numberOfRows: (daysToShow / daysPerRow)

    property int dayWidth: (root.showWeekNumbers ?
                                ((width - weekHeaderWidth) / daysPerRow) - spacing : // No spacing on right, spacing in between weekheader and monthgrid
                                (width -  rightPadding  - leftPadding - weekHeaderWidth - (spacing * (daysPerRow - 1))) / daysPerRow) // No spacing on left or right of month grid when no week header

    property int dayHeight: ((height - topPadding - bottomPadding - bgLoader.dayLabelsBar.height) / numberOfRows) - spacing

    // Day number, two event rows, and the overflow action must remain fully usable.
    readonly property real minimumGridHeight: (Maui.Style.rowHeight * 4 + Maui.Style.space.small * 3
                                               + Maui.Style.space.tiny * 3 + spacing) * numberOfRows
                                              + topPadding + bottomPadding
                                              + (bgLoader ? bgLoader.dayLabelsBar.height : 0)

    readonly property bool isDark: CalendarUiUtils.darkMode
    //    readonly property int mode: MauiCalendar.CalendarApplication.Event

    //    implicitHeight: (numberOfRows > 1 ? Maui.Style.units.gridUnit * 10 * numberOfRows : numberOfLinesShown * Maui.Style.units.gridUnit) + bgLoader.dayLabelsBar.height +topPadding + bottomPadding
    //    height: implicitHeight
    readonly property bool isWide : dayWidth > Maui.Style.units.gridUnit * 5

    padding: Maui.Style.space.medium
    spacing: Maui.Style.space.small
    background: null
    
    signal dateClicked(var date)
    signal dateDoubleClicked(var date)
    signal incidenceClicked(var incidence, var occurrence)
    signal incidenceRightClicked(var incidence, var occurrence, bool recurring, int collectionId, var anchor, real x, real y)
    signal dateContextRequested(var date, var anchor, real x, real y)
    signal moreEventsClicked(var date, var anchor, real x, real y)
    
    contentItem: Loader
    {
        id: backgroundLoader
        asynchronous: !root.isCurrentView
        sourceComponent: Column
        {
            id: rootBackgroundColumn
            spacing: root.spacing

            property alias dayLabelsBar: dayLabelsBarComponent
            MauiCalendar.DayLabelsBar
            {
                id: dayLabelsBarComponent
                delegate: root.dayHeaderDelegate
                startDate: root.startDate
                dayWidth: root.dayWidth
                daysToShow: root.daysPerRow
                spacing: root.spacing
                visible: root.showDayHeaders
                anchors.leftMargin: root.showWeekNumbers ? weekHeaderWidth + root.spacing : 0
                anchors.left: parent.left
                anchors.right: parent.right
            }

            Repeater
            {
                model: multiDayLayout

                //One row => one week
                Item
                {
                    id: weekRow
                    required property int index
                    required property var incidences
                    width: parent.width
                    height: root.dayHeight
                    clip: true

                    RowLayout
                    {
                        width: parent.width
                        height: parent.height
                        spacing: root.spacing

                        Loader
                        {
                            id: weekHeader
                            sourceComponent: root.weekHeaderDelegate
                            property date startDate: DateUtils.addDaysToDate(root.startDate, weekRow.index * 7)
                            Layout.preferredWidth: weekHeaderWidth
                            Layout.fillHeight: true
                            active: root.showWeekNumbers
                            visible: root.showWeekNumbers
                        }

                        Item
                        {
                            id: dayDelegate
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            property date startDate: DateUtils.addDaysToDate(root.startDate, weekRow.index * 7)

                            //Grid
                            Row
                            {
                                spacing: root.spacing
                                height: parent.height

                                Repeater
                                {
                                    id: gridRepeater
                                    model: root.daysPerRow

                                    QQC2.Button
                                    {
                                        id: gridItem
                                        required property int index
                                        Maui.Theme.colorSet: Maui.Theme.View
                                        Maui.Theme.inherit: false

                                        height: root.dayHeight
                                        width: root.dayWidth
                                        clip: true
                                        enabled: root.dayCards ? gridItem.isCurrentMonth : root.daysToShow > 1
                                        visible: root.showDayIndicator
                                        padding: Maui.Style.space.small
                                        onClicked: root.dateClicked(gridItem.date)
                                        onDoubleClicked: root.dateDoubleClicked(gridItem.date)

                                        TapHandler
                                        {
                                            acceptedButtons: Qt.RightButton
                                            onTapped: function(eventPoint) { root.dateContextRequested(gridItem.date, gridItem, eventPoint.position.x, eventPoint.position.y) }
                                        }

                                        property date gridSquareDate: date
                                        property date date: DateUtils.addDaysToDate(dayDelegate.startDate, gridItem.index)
                                        property int day: date.getDate()
                                        property int month: date.getMonth()
                                        property int year: date.getFullYear()
                                        property bool isToday: day === root.currentDay && month === root.currentMonth && year === root.currentYear
                                        property bool isSelected: root.selectedDate
                                                && day === root.selectedDate.getDate()
                                                && month === root.selectedDate.getMonth()
                                                && year === root.selectedDate.getFullYear()
                                        property bool isCurrentMonth: month === root.month

                                        background: Rectangle
                                        {
                                            z: -1
                                            color: {
                                                if (root.dayCards) {
                                                    if (!gridItem.isCurrentMonth)
                                                        return "transparent"
                                                    if (gridItem.hovered && !gridItem.isToday)
                                                        return Maui.Theme.hoverColor
                                                    return Maui.Theme.alternateBackgroundColor
                                                }
                                                return gridItem.isToday || gridItem.isSelected ? Maui.Theme.highlightColor :
                                                       gridItem.hovered ? Maui.Theme.hoverColor : "transparent"
                                            }
                                            border.color: root.dayCards && gridItem.isCurrentMonth
                                                          ? (gridItem.isToday ? Maui.Theme.highlightColor :
                                                             (gridItem.isSelected ? Qt.darker(Maui.Theme.textColor, 2.2) : Maui.Theme.backgroundColor))
                                                          : "transparent"
                                            border.width: root.dayCards && gridItem.isCurrentMonth ? 1 : 0
                                            radius: Maui.Style.radiusV
                                        }

                                        contentItem: Item
                                        {
                                            id: eventCell
                                            clip: true
                                            property int singleDayEventCount: 0

                                            function spanningCountForDate()
                                            {
                                                let count = 0
                                                for (let laneIndex = 0; laneIndex < weekRow.incidences.length; laneIndex++)
                                                {
                                                    const lane = weekRow.incidences[laneIndex]
                                                    for (let itemIndex = 0; itemIndex < lane.length; itemIndex++)
                                                    {
                                                        const incidence = lane[itemIndex]
                                                        if (incidence.incidenceType !== MauiCalendar.IncidenceWrapper.TypeTodo
                                                            && Number(incidence.starts) <= gridItem.index
                                                            && gridItem.index < Number(incidence.starts) + Number(incidence.duration))
                                                            count++
                                                    }
                                                }
                                                return count
                                            }

                                            function visibleSpanningRowsForDate()
                                            {
                                                let rows = 0
                                                for (let laneIndex = 0; laneIndex < Math.min(weekRow.incidences.length, 2); laneIndex++)
                                                {
                                                    const lane = weekRow.incidences[laneIndex]
                                                    for (let itemIndex = 0; itemIndex < lane.length; itemIndex++)
                                                    {
                                                        const incidence = lane[itemIndex]
                                                        if (incidence.incidenceType !== MauiCalendar.IncidenceWrapper.TypeTodo
                                                            && Number(incidence.starts) <= gridItem.index
                                                            && gridItem.index < Number(incidence.starts) + Number(incidence.duration))
                                                            rows = laneIndex + 1
                                                    }
                                                }
                                                return rows
                                            }

                                            QQC2.Label
                                            {
                                                id: _dateLabel
                                                anchors.left: root.dayCards ? parent.left : undefined
                                                anchors.horizontalCenter: root.dayCards ? undefined : parent.horizontalCenter
                                                anchors.verticalCenter: root.dayCards || root.isWide ? undefined : parent.verticalCenter
                                                anchors.top: root.dayCards || root.isWide ? parent.top : undefined
                                                anchors.topMargin: root.dayCards || root.isWide ? Maui.Style.space.tiny : 0
                                                visible: root.showDayIndicator
                                                text: gridItem.date.toLocaleDateString(Qt.locale(), gridItem.day == 1 && root.isWide ? "d MMM" : "d")
                                                renderType: Text.QtRendering
                                                horizontalAlignment: root.dayCards ? Text.AlignLeft : Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter

                                                color: root.dayCards
                                                       ? (!gridItem.isCurrentMonth ? Qt.alpha(Maui.Theme.textColor, 0.5) : Maui.Theme.textColor)
                                                       : (gridItem.isToday || gridItem.isSelected ? Maui.Theme.highlightedTextColor :
                                                          (!gridItem.isCurrentMonth ? Qt.alpha(Maui.Theme.textColor, 0.5) : Maui.Theme.textColor))
                                                font.bold: root.isWide
                                                font.weight: root.isWide ? Font.Bold : Font.Normal
                                                font.pointSize: root.isWide ? Maui.Style.fontSizes.big : Maui.Style.fontSizes.small
                                            }

                                            Flow
                                            {
                                                anchors.left: parent.left
                                                anchors.right: parent.right
                                                anchors.top: _dateLabel.bottom
                                                anchors.bottom: parent.bottom
                                                anchors.topMargin: Maui.Style.space.small + (root.dayCards ? eventCell.visibleSpanningRowsForDate() * Maui.Style.rowHeight : 0)
                                                spacing: Maui.Style.space.tiny
                                                clip: true

                                                Repeater
                                                {
                                                    model: MauiCalendar.IncidenceOccurrenceModel
                                                    {
                                                        start: gridItem.date
                                                        length: 0
                                                        filter: MauiCalendar.Filter
                                                    }

                                                    delegate: QQC2.Button
                                                    {
                                                        id: incidenceEvent
                                                        required property string summary
                                                        required property bool allDay
                                                        required property var color
                                                        required property var incidencePtr
                                                        required property var startTime
                                                        required property var endTime
                                                        required property bool recurs
                                                        required property int collectionId
                                                        required property int incidenceType
                                                        property int singleDayEventIndex: -1
                                                        readonly property bool singleDayEvent: gridItem.isCurrentMonth && ((root.dayCards && incidenceType === MauiCalendar.IncidenceWrapper.TypeTodo && startTime.toDateString() === gridItem.date.toDateString()) || (!allDay && startTime.toDateString() === gridItem.date.toDateString() && endTime.toDateString() === gridItem.date.toDateString()))

                                                        Component.onCompleted:
                                                        {
                                                            if (singleDayEvent)
                                                            {
                                                                singleDayEventIndex = eventCell.singleDayEventCount
                                                                eventCell.singleDayEventCount++
                                                            }
                                                        }
                                                        Component.onDestruction: if (singleDayEvent) eventCell.singleDayEventCount--

                                                        implicitWidth: parent.width
                                                        implicitHeight: Maui.Style.rowHeight
                                                        padding: Maui.Style.space.tiny
                                                        text: summary
                                                        visible: singleDayEvent && singleDayEventIndex < Math.max(0, 2 - (root.dayCards ? eventCell.spanningCountForDate() : 0))
                                                        onClicked: root.incidenceClicked(incidencePtr, startTime)

                                                        TapHandler
                                                        {
                                                            acceptedButtons: Qt.RightButton
                                                            onTapped: function(eventPoint) { root.incidenceRightClicked(incidencePtr, startTime, recurs, collectionId, parent, eventPoint.position.x, eventPoint.position.y) }
                                                        }

                                                        contentItem: RowLayout
                                                        {
                                                            spacing: Maui.Style.space.tiny

                                                            Rectangle
                                                            {
                                                                Layout.preferredWidth: Maui.Style.space.tiny / 2
                                                                Layout.preferredHeight: Maui.Style.space.medium
                                                                Layout.alignment: Qt.AlignVCenter
                                                                radius: Maui.Style.radiusV
                                                                color: incidenceEvent.color
                                                            }

                                                            QQC2.Label
                                                            {
                                                                id: eventLabel
                                                                Layout.fillWidth: true
                                                                text: (incidenceEvent.allDay ? "" : Qt.formatTime(incidenceEvent.startTime, "HH:mm") + " ") + incidenceEvent.summary
                                                                color: Maui.Theme.textColor
                                                                elide: Text.ElideRight
                                                            }
                                                        }

                                                        background: Rectangle
                                                        {
                                                            radius: Maui.Style.radiusV
                                                            color: Qt.alpha(incidenceEvent.color, 0.18)
                                                        }
                                                    }
                                                }

                                                QQC2.Button
                                                {
                                                    id: moreEventsButton
                                                    visible: eventCell.singleDayEventCount + (root.dayCards ? eventCell.spanningCountForDate() : 0) > 2
                                                    implicitHeight: Maui.Style.rowHeight
                                                    padding: Maui.Style.space.tiny
                                                    text: i18n("+%1 more", eventCell.singleDayEventCount + (root.dayCards ? eventCell.spanningCountForDate() : 0) - 2)
                                                    onClicked: root.moreEventsClicked(gridItem.date, moreEventsButton, width / 2, height / 2)

                                                    TapHandler
                                                    {
                                                        acceptedButtons: Qt.RightButton
                                                        onTapped: function(eventPoint) { root.dateContextRequested(gridItem.date, parent, eventPoint.position.x, eventPoint.position.y) }
                                                    }
                                                }
                                            }

                                        }

                                    }
                                }
                            }
                        }
                    }

                    Repeater
                    {
                        model: weekRow.incidences

                        delegate: Item
                        {
                            required property var modelData
                            required property int index
                            anchors.fill: weekRow

                            Repeater
                            {
                                model: parent.modelData

                                delegate: QQC2.Button
                                {
                                    id: spanningEvent
                                    required property var modelData
                                    x: root.weekHeaderWidth + root.spacing + Number(modelData.starts) * (root.dayWidth + root.spacing)
                                    y: Maui.Style.rowHeight + parent.index * Maui.Style.rowHeight
                                    width: Number(modelData.duration) * (root.dayWidth + root.spacing) - root.spacing
                                    height: Maui.Style.rowHeight
                                    padding: Maui.Style.space.tiny
                                    text: modelData.text
                                    visible: modelData.incidencePtr !== undefined
                                        && (!root.dayCards || (modelData.incidenceType !== MauiCalendar.IncidenceWrapper.TypeTodo && parent.index < 2))
                                    onClicked: root.incidenceClicked(modelData.incidencePtr, modelData.startTime)

                                    TapHandler
                                    {
                                        acceptedButtons: Qt.RightButton
                                        onTapped: function(eventPoint) { root.incidenceRightClicked(modelData.incidencePtr, modelData.startTime, modelData.recurs, modelData.collectionId, parent, eventPoint.position.x, eventPoint.position.y) }
                                    }

                                    background: Rectangle
                                    {
                                        radius: Maui.Style.radiusV
                                        color: root.dayCards ? Qt.alpha(spanningEvent.modelData.color, 0.18) : "transparent"
                                        border.color: root.dayCards ? "transparent" : spanningEvent.modelData.color
                                        border.width: root.dayCards ? 0 : Maui.Style.units.smallSpacing / 2
                                    }

                                    contentItem: RowLayout
                                    {
                                        spacing: Maui.Style.space.tiny

                                        Rectangle
                                        {
                                            visible: root.dayCards
                                            Layout.preferredWidth: Maui.Style.space.tiny / 2
                                            Layout.preferredHeight: Maui.Style.space.medium
                                            Layout.alignment: Qt.AlignVCenter
                                            radius: Maui.Style.radiusV
                                            color: spanningEvent.modelData.color
                                        }

                                        QQC2.Label
                                        {
                                            Layout.fillWidth: true
                                            text: spanningEvent.modelData.text
                                            color: Maui.Theme.textColor
                                            elide: Text.ElideRight
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    //    Loader {
    //        id: foregroundLoader
    //        anchors.fill: parent
    //        asynchronous: !root.isCurrentView
    //        sourceComponent: Column {
    //            id: rootForegroundColumn
    //            spacing: root.spacing
    //            anchors {
    //                fill: parent
    //                topMargin: root.bgLoader.dayLabelsBar.height + root.spacing
    //                leftMargin: root.showWeekNumbers ? weekHeaderWidth + root.spacing : 0
    //            }

    //            //Weeks
    //            Repeater {
    //                model: root.model
    //                //One row => one week
    //                Item {
    //                    width: parent.width
    //                    height: root.dayHeight
    //                    clip: true
    //                    RowLayout {
    //                        width: parent.width
    //                        height: parent.height
    //                        spacing: root.spacing
    //                        Item {
    //                            id: dayDelegate
    //                            Layout.fillWidth: true
    //                            Layout.fillHeight: true
    //                            property date startDate: periodStartDate

    //                            ListView {
    //                                id: linesRepeater

    //                                anchors {
    //                                    fill: parent
    //                                    // Offset for date
    //                                    topMargin: root.showDayIndicator ? Kirigami.Units.gridUnit + Kirigami.Units.largeSpacing * 1.5 : 0
    //                                    rightMargin: spacing
    //                                }

    //                                // DO NOT use a ScrollView as a bug causes this to crash randomly.
    //                                // So we instead make the ListView act like a ScrollView on desktop. No crashing now!
    //                                flickableDirection: Flickable.VerticalFlick
    //                                boundsBehavior: Kirigami.Settings.isMobile ? Flickable.DragAndOvershootBounds : Flickable.StopAtBounds
    //                                QQC2.ScrollBar.vertical: QQC2.ScrollBar {}

    //                                clip: true
    //                                spacing: root.listViewSpacing

    //                                DayMouseArea {
    //                                    id: listViewMenu
    //                                    anchors.fill: parent
    //                                    z: -1

    //                                    function useGridSquareDate(type, root, globalPos) {
    //                                        for(var i in root.children) {
    //                                            var child = root.children[i];
    //                                            var localpos = child.mapFromGlobal(globalPos.x, globalPos.y);

    //                                            if(child.contains(localpos) && child.gridSquareDate) {
    //                                                CalendarUiUtils.setUpAdd(type, child.gridSquareDate);
    //                                            } else {
    //                                                useGridSquareDate(type, child, globalPos);
    //                                            }
    //                                        }
    //                                    }

    //                                    onAddNewIncidence: useGridSquareDate(type, applicationWindow().contentItem, this.mapToGlobal(clickX, clickY))
    //                                    onDeselect: CalendarUiUtils.appMain.incidenceInfoDrawer.close()
    //                                }

    //                                model: incidences
    //                                onCountChanged: {
    //                                    root.numberOfLinesShown = count
    //                                }

    //                                delegate: Item {
    //                                    id: line
    //                                    height: Kirigami.Units.gridUnit + Kirigami.Units.smallSpacing

    //                                    //Incidences
    //                                    Repeater {
    //                                        id: incidencesRepeater
    //                                        model: modelData

    //                                        DayGridViewIncidenceDelegate {
    //                                            id: incidenceDelegate
    //                                            dayWidth: root.dayWidth
    //                                            height: line.height
    //                                            parentViewSpacing: root.spacing
    //                                            horizontalSpacing: linesRepeater.spacing
    //                                            openOccurrenceId: root.openOccurrence ? root.openOccurrence.incidenceId : ""
    //                                            isDark: root.isDark
    //                                            dragDropEnabled: root.dragDropEnabled
    //                                        }
    //                                    }
    //                                }
    //                            }
    //                        }
    //                    }
    //                }
    //            }
    //        }
    //    }
}
