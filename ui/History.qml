import QtQuick

// The last 60 seconds of cabin temperature against the target. Gaps are real:
// nothing is drawn for moments when the screen did not know the temperature.
Canvas {
    id: c
    property var points: []
    function add(temp, target) {
        points.push({ temp: temp, target: target })
        if (points.length > 240) points.shift()
        requestPaint()
    }
    onWidthChanged: requestPaint()
    onPaint: {
        const g = getContext("2d")
        g.reset()
        let lo = 99, hi = -99
        for (const p of points) {
            lo = Math.min(lo, p.target, p.temp ?? p.target); hi = Math.max(hi, p.target, p.temp ?? p.target)
        }
        if (points.length < 2) return
        lo = Math.floor(lo - 1); hi = Math.ceil(hi + 1)
        const left = 34, X = i => left + (width - left - 4) * (i + 240 - points.length) / 239
        const Y = t => 8 + (height - 16) * (hi - t) / (hi - lo)
        g.font = "13px sans-serif"; g.fillStyle = "#A9AFB3"; g.textBaseline = "middle"
        g.fillText(hi + "°", 0, Y(hi) + 4); g.fillText(lo + "°", 0, Y(lo) - 4)
        const line = (key, color, w) => {
            g.strokeStyle = color; g.lineWidth = w; g.beginPath()
            let pen = false
            points.forEach((p, i) => {
                if (p[key] === null) { pen = false; return }
                pen ? g.lineTo(X(i), Y(p[key])) : g.moveTo(X(i), Y(p[key])); pen = true
            })
            g.stroke()
        }
        line("target", "#7C8388", 1.5)
        line("temp", "#E9E4DA", 2.5)
    }
}
