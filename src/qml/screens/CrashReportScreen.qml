import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

// Settings > Help > Crash report: one card per report of a run that did not end, each with Send and Delete, since what the app
// keeps it must let you remove; below, the folder and the address, for whoever has no mail program. Send makes one file, shows
// it in its folder and opens a mail: the last step is the person's, nothing leaves by itself. **The title is the same in every
// language**, as the mail's subject. Desktop only, by its row: a phone keeps no marker, so it has no reports.
SettingsPage
{
  id: crash_page
  objectName: "crashReportScreen"
  title: "Crash report"

  Component.onCompleted: crashReportController.refresh()

  PlainLabel
  {
    objectName: "crashReportEmpty"
    visible: crashReportController.reports.length === 0
    Layout.fillWidth: true
    Layout.leftMargin: 14
    Layout.rightMargin: 14
    wrapMode: Text.WordWrap
    color: theme.textSecondaryColor
    text: qsTr( "No crashes recorded." )
  }

  Repeater
  {
    model: crashReportController.reports

    SettingsSection
    {
      id: report_card
      required property var modelData
      Layout.fillWidth: true

      SettingsRow
      {
        objectName: "crashReportRow"
        iconName: "alert"
        title: report_card.modelData.when
        // The version; after a Send, the file it made and, on its own line, its size, which matters for a mail.
        subtitle: [ report_card.modelData.details, report_card.modelData.zipName,
                    report_card.modelData.zipName.length > 0 ? report_card.modelData.zipSize : "" ]
                  .filter( line => line.length > 0 ).join( "\n" )
      }

      // Stacked, full width, the way on first: a dialog's shape, Delete under Send.
      ColumnLayout
      {
        Layout.fillWidth: true
        Layout.margins: 12
        spacing: 8

        // **Never ticked by default**: a snapshot holds pieces of memory. Only a report with one offers the choice.
        RowLayout
        {
          visible: report_card.modelData.hasSnapshot
          Layout.fillWidth: true
          spacing: 4

          CheckBox
          {
            id: snapshot_box
            objectName: "crashReportSnapshotBox"
            checked: false
            Accessible.name: snapshot_text.text
          }

          PlainLabel
          {
            id: snapshot_text
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr( "Add a memory snapshot. It may contain parts of your messages." )
            TapHandler { onTapped: snapshot_box.toggle() }
          }
        }

        // How long it stays: the snapshot is the person's keys in a plain file until it goes.
        PlainLabel
        {
          objectName: "crashReportSnapshotKept"
          visible: report_card.modelData.hasSnapshot
          Layout.fillWidth: true
          wrapMode: Text.WordWrap
          color: theme.textSecondaryColor
          text: qsTr( "Windows' memory snapshot is deleted after 7 days, or once it is in the file you send." )
        }

        ActionButton
        {
          objectName: "crashReportSend"
          Layout.fillWidth: true
          wide: true
          kind: "filled"
          iconName: "send"
          text: qsTr( "Send" )
          enabled: !crashReportController.busy
          onClicked: crashReportController.send( report_card.modelData.fileName, report_card.modelData.hasSnapshot && snapshot_box.checked )
        }

        ActionButton
        {
          objectName: "crashReportDelete"
          Layout.fillWidth: true
          wide: true
          kind: "danger"
          iconName: "trash"
          text: qsTr( "Delete" )
          onClicked: crashReportController.deleteReport( report_card.modelData.fileName )
        }
      }
    }
  }

  SettingsSection
  {
    Layout.fillWidth: true

    SettingsRow
    {
      objectName: "crashReportOpenFolder"
      navigates: true // an action: a button for the keyboard and the assistive tools
      showsChevron: false // it opens no page of ours
      iconName: "folder"
      title: qsTr( "Open the folder" )
      onClicked: crashReportController.openFolder()
    }

    SettingsRow
    {
      objectName: "crashReportCopyAddress"
      navigates: true
      showsChevron: false
      iconName: "copy"
      title: qsTr( "Copy the address" )
      showDivider: false
      onClicked:
      {
        clipboardController.setText( crashReportController.address ) // copies: a Settings row, "Copy the address"
        copied_label.visible = true
        copied_label.Accessible.announce( copied_label.text, Accessible.Polite )
      }
    }

    PlainLabel
    {
      id: copied_label
      objectName: "crashReportCopied"
      visible: false
      Layout.fillWidth: true
      leftPadding: 14
      rightPadding: 14
      bottomPadding: 12
      wrapMode: Text.WordWrap
      color: theme.textSecondaryColor
      text: qsTr( "Copied" )
    }
  }
}
