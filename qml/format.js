.pragma library

function clock(seconds) {
    seconds = Math.max(0, Math.floor(seconds || 0))
    const h = Math.floor(seconds / 3600), m = Math.floor(seconds / 60) % 60, s = seconds % 60
    const two = n => (n < 10 ? "0" : "") + n
    return h > 0 ? h + ":" + two(m) + ":" + two(s) : m + ":" + two(s)
}

function length(seconds) {
    const m = Math.round((seconds || 0) / 60)
    if (m < 1) return ""
    return m >= 60 ? Math.floor(m / 60) + "h " + (m % 60) + "m" : m + "m"
}

function episode(item) {
    return item && item.episode_number !== undefined && item.season_number !== undefined
        ? "S" + item.season_number + " E" + item.episode_number : ""
}

function year(item) {
    if (!item) return ""
    if (item.year) return String(item.year)
    return (item.release_date || item.first_air_date || item.air_date || "").slice(0, 4)
}

function heading(item) {
    return item ? (item.type === "episode" && item.series_title ? item.series_title : item.title) || "" : ""
}

function detail(item) {
    if (!item) return ""
    if (item.type === "episode") return [episode(item), item.title].filter(x => x).join("  ")
    return year(item)
}

function poster(item) {
    return item.type === "episode" ? item.series_poster_url || item.season_poster_url || item.poster_url || ""
                                   : item.poster_url || ""
}

function backdrop(item) {
    return item ? item.backdrop_url || item.series_backdrop_url || "" : ""
}

// Wide artwork for a card. An episode shows its series rather than a still,
// which could give the plot away.
function wide(item) {
    return (item.type === "episode" || item.type === "season" ? item.series_backdrop_url : "") || backdrop(item) || poster(item)
}

// What makes the best copy worth picking, best known first.
function quality(item) {
    const o = item && item.overlay_summary
    if (!o) return []
    const names = { "2160p": "4K", "4320p": "8K" }
    return [names[o.resolution] || o.resolution, o.hdr,
            ["Atmos", "TrueHD", "DTS:X", "DTS-HD"].includes(o.audio) ? o.audio : ""].filter(x => x)
}

function progress(item) {
    return item && item.position_seconds > 0 && item.duration_seconds > 0
        ? Math.min(1, item.position_seconds / item.duration_seconds) : 0
}

function meta(item) {
    if (!item) return ""
    const seconds = item.duration_seconds || (item.runtime || 0) * 60
    const parts = [year(item), item.type === "series" ? "" : length(seconds), item.content_rating,
                   (item.genres || []).slice(0, 3).join(", "),
                   item.rating_imdb ? "IMDb " + item.rating_imdb.toFixed(1) : ""]
    return parts.filter(x => x).join("  ·  ")
}

const languages = { en: "English", de: "German", fr: "French", es: "Spanish", it: "Italian", ja: "Japanese",
    ko: "Korean", zh: "Chinese", pt: "Portuguese", ru: "Russian", nl: "Dutch", sv: "Swedish", no: "Norwegian",
    nb: "Norwegian", da: "Danish", fi: "Finnish", pl: "Polish", cs: "Czech", tr: "Turkish", ar: "Arabic",
    he: "Hebrew", hi: "Hindi", uk: "Ukrainian", hu: "Hungarian", el: "Greek", ro: "Romanian", th: "Thai",
    vi: "Vietnamese", id: "Indonesian" }

function language(code) {
    return languages[code] || (code && code !== "und" ? code.toUpperCase() : "Unknown language")
}
