.pragma library

// Number formatting shared by every view. Written through Qt.locale() so the
// numbers take the language's separators and digits.

function ped(value, digits) {
    return Number(value || 0).toLocaleString(Qt.locale(), 'f', digits === undefined ? 2 : digits)
}

function signed(value, digits) {
    return (value > 0 ? "+" : "") + ped(value, digits)
}

function percent(value, digits) {
    return ped(value, digits === undefined ? 1 : digits) + "%"
}

// "good" at or above break-even, "bad" well below it, "plain" in between.
function returnTone(value) {
    return value >= 100 ? "good" : value >= 90 ? "plain" : "bad"
}
