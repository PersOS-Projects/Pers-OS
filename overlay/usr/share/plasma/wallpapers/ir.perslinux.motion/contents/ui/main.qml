import QtQuick
import org.kde.plasma.plasmoid

WallpaperItem {
    id: root
    property real phase: 0
    readonly property real angle: phase * 2 * Math.PI
    readonly property bool paused: root.configuration.Paused
    loading: art.status === Image.Loading
    Rectangle { anchors.fill: parent; color: "#08140f" }
    Item {
        anchors.fill: parent
        clip: true
        Image {
            id: art
            anchors.centerIn: parent
            width: parent.width * (root.paused ? 1 : 1.055 + 0.025 * (1 - Math.cos(root.angle)))
            height: parent.height * (root.paused ? 1 : 1.055 + 0.025 * (1 - Math.cos(root.angle)))
            anchors.horizontalCenterOffset: root.paused ? 0 : parent.width * 0.012 * Math.sin(root.angle)
            anchors.verticalCenterOffset: root.paused ? 0 : parent.height * 0.012 * Math.cos(root.angle)
            fillMode: Image.PreserveAspectCrop
            source: root.configuration.Image
            asynchronous: true
            smooth: true
        }
        Rectangle {
            anchors.fill: parent
            color: "#000000"
            opacity: root.paused ? 0 : 0.0175 * (1 - Math.sin(root.angle))
        }
    }
    NumberAnimation on phase {
        from: 0
        to: 1
        duration: 24000
        loops: Animation.Infinite
        running: !root.paused && root.visible
    }
}
