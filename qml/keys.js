.pragma library

// Turns arrows and vim keys into one set of directions.
function direction(event) {
    if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
        return ""
    switch (event.key) {
    case Qt.Key_Left: case Qt.Key_H: return "left"
    case Qt.Key_Right: case Qt.Key_L: return "right"
    case Qt.Key_Up: case Qt.Key_K: return "up"
    case Qt.Key_Down: case Qt.Key_J: return "down"
    case Qt.Key_Return: case Qt.Key_Enter: return "ok"
    }
    return ""
}

function plain(event) {
    return !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
}
