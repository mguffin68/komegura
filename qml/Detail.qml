import QtQuick
import "keys.js" as K
import "format.js" as F

FocusScope {
    id: root
    property string contentId
    property var item: null
    property string error
    property var seasons: []
    property int season: 0
    property var episodes: []
    property int generation: 0
    property string zone: "actions"
    property int action: 0
    property string fileId
    readonly property bool series: !!item && item.type === "series"
    readonly property real position: item && item.user_data ? item.user_data.position_seconds || 0 : 0
    readonly property var target: {
        if (!item) return null
        if (!series) return { id: contentId, position: position }
        return item.play_content_id ? { id: item.play_content_id, position: position } : null
    }
    readonly property bool watched: !!(item && item.user_state && item.user_state.played)
    readonly property bool listed: !!(item && item.user_state && item.user_state.in_watchlist)
    readonly property bool favorite: !!(item && item.user_state && item.user_state.is_favorite)
    readonly property var versions: item && item.versions && !series ? item.versions : []
    readonly property var actions: {
        const a = []
        if (target) a.push(["play", series ? playLabel() : target.position > 0 ? "Resume at " + F.clock(target.position) : "Play", "Enter"])
        if (target && !series && target.position > 0) a.push(["restart", "From the start", "r"])
        a.push(["watched", (series ? "Mark series " : "Mark ") + (watched ? "unwatched" : "watched"), "m"])
        a.push(["list", listed ? "On watchlist" : "Add to watchlist", "a"])
        a.push(["favorite", favorite ? "Favorite ♥" : "Favorite", "f"])
        if (versions.length > 1) a.push(["version", versionName(chosenVersion()), "v"])
        return a
    }
    // The least height that leaves room for the cast below everything else.
    readonly property real shortest: Math.max(poster.visible ? 622 : 526, series ? info.height + 316 + people.pictureHeight : 0)
    readonly property var hints: zone === "episodes" ? [["j k", "Episode"], ["h l", "Season"], ["Enter", "Play"], ["m", "Watched"], ["M", "Season watched"], ["Esc", "Back"]]
                                 : zone === "people" ? [["h l", "Move"], ["k", "Up"], ["Esc", "Back"]]
                                                     : [["Enter", "Select"], ["Esc", "Back"], ["?", "All keys"]]
    function playLabel() {
        const e = episodes.find(x => x.content_id === item.play_content_id)
        const where = item.play_season_number !== undefined && e ? " S" + e.season_number + " E" + e.episode_number : ""
        return (position > 0 ? "Resume" : "Play") + where
    }
    function chosenVersion() { return versions.find(v => String(v.file_id) === fileId) || versions[0] }
    function versionName(v) {
        return v ? [v.edition_raw || "", v.resolution, v.hdr ? "HDR" : "", (v.codec_video || "").toUpperCase()].filter(x => x).join(" ") : ""
    }
    Component.onCompleted: reload()
    function reload() {
        const g = ++generation
        error = ""
        const path = "/catalog/items/" + encodeURIComponent(contentId)
        api.get(path + "?backdrop_width=1920&poster_width=" + Math.ceil(345 * Screen.devicePixelRatio)
                + "&photo_width=" + Math.ceil(132 * Screen.devicePixelRatio), (ok, data, message) => {
            if (g !== generation) return
            if (!ok) { error = message; return }
            // A season has no page of its own; show its series.
            if (data.type === "season" && data.series_id) { season = data.season_number; contentId = data.series_id; reload(); return }
            item = data
            if (data.type === "series") loadSeasons(g)
        })
    }
    function loadSeasons(g) {
        api.get("/catalog/series/" + encodeURIComponent(contentId) + "/seasons", (ok, data, message) => {
            if (g !== generation) return
            if (!ok) { error = message; return }
            const first = seasons.length === 0
            seasons = data.items
            if (!seasons.length) return
            if (first && !seasons.some(s => s.season_number === season && season > 0)) {
                const next = item.play_season_number
                season = seasons.some(s => s.season_number === next) ? next
                       : (seasons.find(s => s.season_number > 0) || seasons[0]).season_number
            }
            loadEpisodes()
        })
    }
    function loadEpisodes() {
        const wanted = season
        api.get("/catalog/series/" + encodeURIComponent(contentId) + "/seasons/" + wanted + "/episodes", (ok, data, message) => {
            if (wanted !== season) return
            if (!ok) { error = message; return }
            const y = list.contentY, at = list.currentIndex, fresh = episodes.length === 0
            episodes = data.items
            const next = episodes.findIndex(e => e.content_id === item.play_content_id)
            list.currentIndex = fresh ? Math.max(0, next) : Math.min(at, episodes.length - 1)
            if (!fresh) list.contentY = y
        })
    }
    function changeSeason(step) {
        const i = seasons.findIndex(s => s.season_number === season) + step
        if (i < 0 || i >= seasons.length) return
        season = seasons[i].season_number
        episodes = []
        loadEpisodes()
    }
    readonly property var chosenSeason: seasons.find(s => s.season_number === season) || null
    readonly property bool seasonWatched: !!(chosenSeason && chosenSeason.user_data && chosenSeason.user_data.played)
    function markSeason() { if (chosenSeason && chosenSeason.content_id) mark(chosenSeason.content_id, !seasonWatched) }
    function markEpisode(e) { mark(e.content_id, !(e.user_data && e.user_data.played)) }
    function mark(id, on) {
        api.send(on ? "POST" : "DELETE", "/watched/" + encodeURIComponent(id), {}, done)
    }
    function done(ok, data, message) { if (ok) reload(); else window.say(message) }
    function run(name) {
        switch (name) {
        case "play": if (target) playback.play(target.id, false, fileId); break
        case "restart": if (target) playback.play(target.id, true, fileId); break
        case "watched": if (item) mark(contentId, !watched); break
        case "list": if (item) api.send(listed ? "DELETE" : "PUT", "/watchlist/" + encodeURIComponent(contentId), {}, done); break
        case "favorite": if (item) api.send(favorite ? "DELETE" : "PUT", "/favorites/" + encodeURIComponent(contentId), {}, done); break
        case "version":
            if (versions.length > 1)
                window.pick("Version", versions.map(v => ({ text: versionName(v), detail: (v.file_size / 1e9).toFixed(1) + " GB", value: String(v.file_id) })),
                            String(chosenVersion().file_id), v => fileId = v)
        }
    }
    Keys.onPressed: event => {
        const d = K.direction(event), plain = K.plain(event)
        const inList = zone === "episodes" && episodes.length > 0
        if (d === "left" || d === "right") {
            const step = d === "left" ? -1 : 1
            if (zone === "people") people.move(step)
            else if (inList) changeSeason(step)
            else action = Math.max(0, Math.min(actions.length - 1, action + step))
        }
        else if (d === "down") { if (zone === "people") {} else if (inList) { if (list.currentIndex < list.count - 1) list.incrementCurrentIndex(); else if (people.visible) zone = "people" } else if (episodes.length) zone = "episodes"; else if (scroll.contentY < scroll.contentHeight - scroll.height) scroll.contentY = Math.min(scroll.contentY + 60, scroll.contentHeight - scroll.height); else if (people.visible) zone = "people" }
        else if (d === "up") { if (zone === "people") zone = episodes.length ? "episodes" : "actions"; else if (inList) { if (list.currentIndex > 0) list.decrementCurrentIndex(); else zone = "actions" } else scroll.contentY = Math.max(0, scroll.contentY - 60) }
        else if (d === "ok") { if (zone === "people") {} else if (inList) playback.play(episodes[list.currentIndex].content_id); else if (actions[action]) run(actions[action][0]) }
        else if (!plain) return
        else if (event.text === "r") { if (inList) playback.play(episodes[list.currentIndex].content_id, true); else run("restart") }
        else if (event.text === "m") { if (inList) markEpisode(episodes[list.currentIndex]); else run("watched") }
        else if (event.text === "M" && series) markSeason()
        else if (event.text === "a") run("list")
        else if (event.text === "f") run("favorite")
        else if (event.text === "v") run("version")
        else return
        event.accepted = true
    }
    Backdrop { width: parent.width; height: Math.min(parent.height * 0.7, 560); source: api.image(F.backdrop(root.item)) }
    Image {
        id: poster
        visible: root.width > 900
        x: 32; y: 32
        // Smaller in a short window, so that the cast fits below it. Whether the
        // cast shows must not matter here, as that depends on this size.
        height: Math.max(345, Math.min(518, root.height - 126 - people.pictureHeight))
        width: Math.round(height / 1.5)
        source: root.item ? api.image(F.poster(root.item)) : ""
        sourceSize.width: Math.ceil(345 * Screen.devicePixelRatio)
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
    }
    Flickable {
        id: scroll
        x: poster.visible ? poster.x + poster.width + 34 : 32
        y: 32
        width: root.width - x - 32
        height: root.series ? Math.min(contentHeight, root.height * 0.5) : (people.visible ? people.y : root.height) - 48
        contentHeight: info.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        Column {
            id: info
            width: Math.min(parent.width, 860)
            spacing: 12
            Label { width: parent.width; text: F.heading(root.item); font.pixelSize: 30; wrapMode: Text.Wrap; maximumLineCount: 2 }
            Label { width: parent.width; visible: !!root.item && root.item.type === "episode"; text: F.detail(root.item); font.pixelSize: 17 }
            Label { width: parent.width; text: F.meta(root.item); color: theme.muted; visible: text !== "" }
            Flow {
                width: parent.width
                spacing: 10
                visible: !!root.item
                Repeater {
                    model: root.actions
                    Action {
                        required property var modelData
                        required property int index
                        text: modelData[1]; key: modelData[2]
                        current: root.zone === "actions" && root.action === index
                        onHovered: { root.zone = "actions"; root.action = index }
                        onActivated: { root.zone = "actions"; root.action = index; root.run(modelData[0]) }
                    }
                }
            }
            Label { width: parent.width; visible: text !== ""; text: root.item ? root.item.overview || "" : ""; wrapMode: Text.Wrap; lineHeight: 1.35; maximumLineCount: root.series ? 4 : 30 }
            Label {
                width: parent.width; visible: text !== "" && !root.series && !people.visible
                wrapMode: Text.Wrap; color: theme.muted; lineHeight: 1.3
                text: root.item && root.item.cast && root.item.cast.length ? "With " + root.item.cast.slice(0, 8).map(c => c.name).join(", ") : ""
            }
            Label { width: parent.width; visible: root.error !== ""; text: root.error; color: theme.red; wrapMode: Text.Wrap }
        }
    }
    People {
        id: people
        // Left out where the window is too short for it and the rest of the page.
        visible: people.people.length > 0 && root.height >= root.shortest
        width: root.width
        // At the bottom, or right below a film's poster and text in a tall window.
        y: Math.min(root.height - height - 6,
                    root.series ? Infinity : 50 + Math.max(poster.visible ? poster.height : 0, info.height))
        // Once the poster is at its smallest, the pictures shrink too.
        pictureHeight: Math.max(150, Math.min(198, root.height - 472))
        item: root.item
        current: root.zone === "people"
        onVisibleChanged: if (!visible && root.zone === "people") root.zone = "actions"
    }
    ListView {
        id: tabs
        visible: root.series && root.seasons.length > 0
        anchors { left: list.left; leftMargin: 12; right: seasonMark.left; rightMargin: 16; bottom: list.top; bottomMargin: 8 }
        height: 20
        orientation: ListView.Horizontal
        spacing: 22
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 120
        model: root.seasons
        currentIndex: root.seasons.findIndex(s => s.season_number === root.season)
        delegate: Label {
            required property var modelData
            anchors.verticalCenter: parent ? parent.verticalCenter : undefined
            text: (modelData.season_number === 0 ? "Specials" : "Season " + modelData.season_number) + (modelData.user_data && modelData.user_data.played ? " ✓" : "")
            color: modelData.season_number === root.season ? theme.accent : theme.muted
            MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                onClicked: if (root.season !== modelData.season_number) { root.season = modelData.season_number; root.episodes = []; root.loadEpisodes() } }
        }
    }
    Action {
        id: seasonMark
        visible: tabs.visible && !!root.chosenSeason
        anchors { right: parent.right; rightMargin: 34; verticalCenter: tabs.verticalCenter }
        text: root.seasonWatched ? "Mark season unwatched" : "Mark season watched"
        key: "M"
        onActivated: root.markSeason()
    }
    ListView {
        id: list
        visible: root.series
        x: scroll.x - 12
        y: scroll.y + scroll.height + 56
        width: root.width - x - 20
        height: (people.visible ? people.y - 4 : root.height) - y - 8
        clip: true
        model: root.episodes
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 120
        delegate: Rectangle {
            required property var modelData
            required property int index
            readonly property bool here: root.zone === "episodes" && ListView.isCurrentItem
            readonly property var state_: modelData.user_data || ({})
            readonly property bool missing: !(modelData.files && modelData.files.length)
            width: ListView.view.width; height: 40
            radius: theme.radius
            color: here ? theme.surface : "transparent"
            Rectangle { visible: here; width: 2; height: parent.height; color: theme.accent }
            Label { x: 12; width: 34; anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignRight; text: modelData.episode_number; color: theme.muted }
            Label {
                anchors { left: parent.left; leftMargin: 62; right: status.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
                text: modelData.title
                color: here ? theme.accent : state_.played || missing ? theme.muted : theme.foreground
            }
            Label {
                id: status
                anchors { right: tick.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                color: theme.muted
                font.pixelSize: 13
                text: missing ? "no file" : state_.position_seconds > 0 && !state_.played ? F.clock(state_.position_seconds) + " in"
                    : F.length((modelData.runtime || 0) * 60)
            }
            MouseArea { id: mouseArea; anchors.fill: parent; hoverEnabled: true
                onPositionChanged: mouse => { if (!window.pointed(mouseArea, mouse)) return; root.zone = "episodes"; list.currentIndex = index }
                onClicked: if (!missing) playback.play(modelData.content_id) }
            // Above the row's own mouse area, so a click here doesn't play.
            Rectangle {
                id: tick
                anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                width: 22; height: 22
                radius: theme.radius
                color: state_.played ? theme.accent : "transparent"
                border { width: 1; color: state_.played || tickArea.containsMouse ? theme.accent : theme.line }
                Accessible.role: Accessible.CheckBox
                Accessible.name: "Watched"
                Accessible.checked: !!state_.played
                Accessible.onPressAction: root.markEpisode(modelData)
                Label { anchors.centerIn: parent; text: "✓"; font.pixelSize: 12
                    visible: !!state_.played || tickArea.containsMouse
                    color: state_.played ? theme.onAccent : theme.muted }
                MouseArea { id: tickArea; anchors { fill: parent; margins: -8 } hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: { root.zone = "episodes"; list.currentIndex = index; root.markEpisode(modelData) } }
            }
        }
    }
    Label { anchors.centerIn: parent; visible: !root.item && !root.error; text: "Loading…"; color: theme.muted }
    Label { anchors.centerIn: parent; visible: !root.item && root.error !== ""; width: parent.width - 64; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: root.error; color: theme.red }
}
