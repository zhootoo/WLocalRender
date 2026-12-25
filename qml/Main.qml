import QtQuick
import QtQuick.Window
import RenderDemo 1.0

Window {
    id: window
    width: 1100; height: 760
    minimumWidth: 720; minimumHeight: 540
    visible: true
    title: "RenderDemo - QQuickFramebufferObject / OpenGL"
    color: "#111827"

    Text {
        x: 24; y: 20
        text: "Video frames → Y / U / V textures → FBO → Qt Quick"
        color: "#f3f4f6"; font.pixelSize: 23
    }
    Text {
        x: 24; y: 57
        text: "Mock media thread · ~30 fps · OpenGL 3.3 · GPU color conversion"
        color: "#9ca3af"; font.pixelSize: 14
    }
    VideoItem {
        id: video
        objectName: "video"
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: controls.top
                  leftMargin: 24; rightMargin: 24; topMargin: 95; bottomMargin: 22 }
    }
    Row {
        id: controls
        x: 24; y: parent.height - 108; spacing: 12
        Repeater {
            model: [video.running ? "Pause" : "Resume",
                    video.mirrored ? "Mirror: ON" : "Mirror: OFF",
                    video.alternateSize ? "Source: 642 × 480" : "Source: 640 × 360"]
            Rectangle {
                required property string modelData
                required property int index
                width: index === 2 ? 194 : 140; height: 40
                radius: 6; color: mouse.containsMouse ? "#374b6b" : "#263449"
                Text { anchors.centerIn: parent; text: modelData; color: "white"; font.pixelSize: 15 }
                MouseArea {
                    id: mouse
                    anchors.fill: parent; hoverEnabled: true
                    onClicked: {
                        if (index === 0) video.running = !video.running
                        else if (index === 1) video.mirrored = !video.mirrored
                        else video.alternateSize = !video.alternateSize
                    }
                }
            }
        }
    }
    Text {
        x: 24; y: parent.height - 49
        text: video.frameInfo
        color: "#a5b4fc"; font.pixelSize: 14
    }
}
