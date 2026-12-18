import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    visible: true
    width: 1240
    height: 780
    minimumWidth: 980
    minimumHeight: 620
    title: "Camera Stream"
    color: "#111923"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            Label {
                text: "CAMERA STREAM"
                color: "#eef5fc"
                font.bold: true
                font.pixelSize: 21
                Layout.fillWidth: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 560
                radius: 10
                color: "#1a2531"
                border.color: "#2c3d4d"

                Image {
                    anchors.fill: parent
                    anchors.margins: 14
                    fillMode: Image.PreserveAspectFit
                    source: receiver.cameraSource
                    cache: false
                    asynchronous: true
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 14
                    visible: !receiver.cameraStatus.startsWith("LIVE")
                    color: "#d00b1118"
                    radius: 6
                    Column {
                        anchors.centerIn: parent
                        spacing: 8
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "NO SIGNAL"
                            color: "#eef5fc"
                            font.bold: true
                            font.pixelSize: 26
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: receiver.cameraStatus.startsWith("STALE") ? "Camera stream lost" : "Waiting for camera stream"
                            color: "#a8bacb"
                            font.pixelSize: 14
                        }
                    }
                }
            }

            ColumnLayout {
                Layout.preferredWidth: 330
                Layout.minimumWidth: 300
                Layout.fillHeight: true
                spacing: 14

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredHeight: 0.56
                    radius: 10; color: "#1a2531"; border.color: "#2c3d4d"
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 14; spacing: 10
                        Label { text: "GPS TELEMETRY"; color: "#cbd8e4"; font.bold: true; font.pixelSize: 15 }
                        Label {
                            Layout.fillWidth: true
                            text: receiver.gpsStatus
                            color: receiver.gpsStatus.startsWith("CONNECTED") ? "#70d6a1" : "#f0be69"
                            wrapMode: Text.Wrap
                        }
                        Label {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            text: receiver.gpsDetails
                            color: "#e2eaf1"
                            font.family: "monospace"
                            lineHeight: 1.2
                            wrapMode: Text.Wrap
                            verticalAlignment: Text.AlignTop
                        }
                        Label { text: "UDP port 5005"; color: "#90a8be" }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredHeight: 0.44
                    radius: 10; color: "#1a2531"; border.color: "#2c3d4d"
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 14; spacing: 9
                        Label { text: "MOTOR COMMANDS"; color: "#cbd8e4"; font.bold: true; font.pixelSize: 15 }
                        Label { Layout.fillWidth: true; text: receiver.motorStatus; color: "#f0be69"; wrapMode: Text.Wrap }
                        GridLayout {
                            Layout.fillWidth: true
                            columns: 3
                            Button {
                                text: "Left"
                                Layout.fillWidth: true
                                onPressed: receiver.requestMotorCommand(1)
                                onReleased: receiver.requestMotorCommand(0)
                            }
                            Button { text: "Stop"; Layout.fillWidth: true; onPressed: receiver.requestMotorCommand(0) }
                            Button {
                                text: "Right"
                                Layout.fillWidth: true
                                onPressed: receiver.requestMotorCommand(2)
                                onReleased: receiver.requestMotorCommand(0)
                            }
                        }
                        Label {
                            Layout.fillWidth: true
                            text: "Left sends L,500 · Right sends R,500 · Stop sends 0,0 to UDP port 5006."
                            color: "#90a8be"
                            wrapMode: Text.Wrap
                            font.pixelSize: 12
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: receiver.cameraStatus
                color: "#a8d8ff"
                elide: Text.ElideRight
            }
            Button {
                text: receiver.cameraRunning ? "Stop receiving" : "Start receiving"
                onClicked: receiver.cameraRunning ? receiver.stopCamera() : receiver.startCamera()
            }
        }
    }

    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 30
        color: "#3b2528"
        visible: receiver.lastError !== "No errors"
        Label {
            anchors { fill: parent; leftMargin: 12; rightMargin: 12 }
            text: "ERROR · " + receiver.lastError
            color: "#ffd0d0"
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
    }
}
