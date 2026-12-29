import QtQuick
import Komegura 1.0
import "keys.js" as K
import "format.js" as F

FocusScope {
    id: root
    property bool osd: true
    readonly property bool showing: osd || video.paused || playback.loading || playback.error !== "" || bar.dragging
    function poke() { osd = true; hide.restart() }
    onVisibleChanged: if (visible) { forceActiveFocus(); poke() }
    Timer { id: hide; interval: 2600; onTriggered: root.osd = false }

    function pickAudio() {
        window.pick("Audio", playback.audioTracks.map(t => ({ text: F.language(t.language), detail: t.detail, value: t.index })),
                    playback.audioIndex, i => playback.selectAudio(i))
    }
    function pickSubtitle() {
        window.pick("Subtitles", [{ text: "Off", value: -1 }].concat(playback.subtitleTracks.map((t, i) => ({
            text: F.language(t.language) + (t.forced ? ", forced" : "") + (t.hearing_impaired ? ", SDH" : ""), detail: t.detail, value: i }))),
            playback.subtitleIndex, i => playback.selectSubtitle(i))
    }
    function pickQuality() {
        window.pick("Quality", playback.qualities.map(q => ({ text: q.display_name || q.label,
            detail: q.bitrate_kbps ? (q.bitrate_kbps / 1000).toFixed(1) + " Mbps" : "as stored", value: q.label })),
            playback.quality, q => playback.selectQuality(q))
    }
    Keys.onPressed: event => {
        const c = event.text
        event.accepted = true
        if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier)) { event.accepted = false; return }
        if (event.key === Qt.Key_Escape && window.fullscreen) { window.fullscreen = false; return }
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Backspace || c === "q") { playback.stop(); return }
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) playback.togglePause()
        else if (c === "h" || event.key === Qt.Key_Left) playback.seekBy(-10)
        else if (c === "l" || event.key === Qt.Key_Right) playback.seekBy(10)
        else if (c === "H" || event.key === Qt.Key_PageDown) playback.seekBy(-60)
        else if (c === "L" || event.key === Qt.Key_PageUp) playback.seekBy(60)
        else if (c === "k" || event.key === Qt.Key_Up) video.volume += 5
        else if (c === "j" || event.key === Qt.Key_Down) video.volume -= 5
        else if (c === "m") video.muted = !video.muted
        else if (c === "f") window.fullscreen = !window.fullscreen
        else if (c === "s") pickSubtitle()
        else if (c === "a") pickAudio()
        else if (c === "v") pickQuality()
        else if (c === "i") playback.skipMarker()
        else if (c === "n") playback.playNext()
        else if (c >= "0" && c <= "9" && c !== "") playback.seekTo(playback.duration * Number(c) / 10)
        else { event.accepted = false; return }
        poke()
    }

    Rectangle { anchors.fill: parent; color: "black" }
    MpvItem {
        id: video
        anchors.fill: parent
        // Keeps subtitles clear of the panel while it is up.
        subtitleHeight: panel.visible && height > 0 ? 100 * (1 - panel.height / height) : 100
        Component.onCompleted: playback.player = video
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: root.showing ? Qt.ArrowCursor : Qt.BlankCursor
        onPositionChanged: root.poke()
        onClicked: playback.togglePause()
        onDoubleClicked: { playback.togglePause(); window.fullscreen = !window.fullscreen }
        onWheel: wheel => { video.volume += wheel.angleDelta.y > 0 ? 5 : -5; root.poke() }
    }

    Label {
        anchors.centerIn: parent
        visible: playback.error === "" && (playback.loading || video.buffering)
        text: playback.loading ? "Loading…" : "Buffering…"
        color: "white"
    }
    Rectangle {
        visible: playback.error !== ""
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 520); height: problem.height + 48
        color: theme.background
        radius: theme.radius
        border { width: 2; color: theme.red }
        Column {
            id: problem
            x: 24; y: 24; width: parent.width - 48
            spacing: 16
            Label { width: parent.width; wrapMode: Text.Wrap; text: playback.error }
            Action { text: "Go back"; key: "Esc"; current: true; onActivated: playback.stop() }
        }
    }

    Action {
        visible: playback.marker !== ""
        anchors { right: parent.right; bottom: panel.top; margins: 24 }
        current: true
        text: playback.marker === "credits" && playback.nextTitle ? "Next episode" : "Skip " + playback.marker
        key: "i"
        onActivated: playback.skipMarker()
    }

    Rectangle {
        id: panel
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 104
        color: Qt.rgba(theme.background.r, theme.background.g, theme.background.b, 0.92)
        opacity: root.showing ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 140 } }
        MouseArea { anchors.fill: parent; hoverEnabled: true; onPositionChanged: root.poke() }
        Label {
            anchors { left: parent.left; leftMargin: 24; top: parent.top; topMargin: 14; right: time.left; rightMargin: 24 }
            text: [playback.title, playback.subtitle].filter(x => x).join("   ")
        }
        Label {
            id: time
            anchors { right: parent.right; rightMargin: 24; top: parent.top; topMargin: 14 }
            text: (video.paused ? "Paused   " : "") + F.clock(bar.dragging ? bar.target : playback.position) + " / " + F.clock(playback.duration)
        }
        Item {
            id: bar
            property bool dragging: drag.pressed
            property real target: 0
            readonly property real share: playback.duration > 0 ? (dragging ? target : playback.position) / playback.duration : 0
            anchors { left: parent.left; right: parent.right; leftMargin: 24; rightMargin: 24; top: parent.top; topMargin: 42 }
            height: 20
            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 4; color: theme.line }
            Rectangle { anchors.verticalCenter: parent.verticalCenter; height: 4; color: theme.muted
                width: parent.width * Math.min(1, playback.duration > 0 ? (video.cached + playback.position - video.position) / playback.duration : 0) }
            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width * Math.min(1, bar.share); height: 4; color: theme.accent }
            Rectangle { x: parent.width * Math.min(1, bar.share) - 2; anchors.verticalCenter: parent.verticalCenter; width: 4; height: 16; color: theme.accent }
            MouseArea {
                id: drag
                anchors.fill: parent
                function at(x) { return Math.max(0, Math.min(1, x / width)) * playback.duration }
                onPressed: mouse => bar.target = at(mouse.x)
                onPositionChanged: mouse => { bar.target = at(mouse.x); root.poke() }
                onReleased: playback.seekTo(bar.target)
            }
        }
        Hints {
            anchors { left: parent.left; leftMargin: 24; bottom: parent.bottom; bottomMargin: 14 }
            keys: [["Space", "Pause"], ["s", "Subtitles"], ["a", "Audio"], ["v", "Quality"]]
                .concat(playback.nextTitle ? [["n", "Next"]] : []).concat([["f", "Full screen"], ["q", "Stop"]])
        }
        Label {
            anchors { right: parent.right; rightMargin: 24; bottom: parent.bottom; bottomMargin: 14 }
            visible: root.width > 900
            font.pixelSize: 12
            color: theme.muted
            text: [video.muted ? "Muted" : "Volume " + Math.round(video.volume), playback.delivery === "original_http" ? "Original file" : playback.delivery ? "Converted by server" : "",
                   video.hwdec && video.hwdec !== "no" ? "GPU decoding" : ""].filter(x => x).join("  ·  ")
        }
    }
}
