import QtQuick

Rectangle {
    id: card
    property var symbol: ({})
    property bool missing: false
    implicitWidth: 110; implicitHeight: 110
    color: Theme.raised; radius: 12; border.color: Theme.border
    readonly property color ink: Theme.ink
    readonly property color accent: Theme.accent
    onSymbolChanged: drawing.requestPaint()
    onInkChanged: drawing.requestPaint()
    onAccentChanged: drawing.requestPaint()
    Text { anchors.centerIn: parent; visible: card.missing; text: "?"; font.pixelSize: 38; color: Theme.accent; Accessible.name: "Missing next card" }
    Canvas {
        id: drawing
        anchors.fill: parent; visible: !card.missing
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            var ctx = getContext("2d"); ctx.clearRect(0, 0, width, height)
            var s = card.symbol
            if (!s || !s.shape || card.missing || width <= 24 || height <= 24) return
            var n = Math.max(1, Math.min(5, s.count))
            var cols = n === 1 ? 1 : n <= 4 ? 2 : 3
            var rows = Math.ceil(n / cols)
            var cell = Math.min((width - 24) / cols, (height - 24) / rows)
            var r = cell * .32
            for (var i = 0; i < n; ++i) {
                ctx.save()
                ctx.translate(width / 2 + (i % cols - (cols - 1) / 2) * cell, height / 2 + (Math.floor(i / cols) - (rows - 1) / 2) * cell)
                ctx.rotate((s.angle || 0) * Math.PI / 180)
                ctx.beginPath()
                if (s.shape === "circle") ctx.arc(0, 0, r, 0, Math.PI * 2)
                else if (s.shape === "square") ctx.rect(-r, -r, r * 2, r * 2)
                else if (s.shape === "diamond") { ctx.moveTo(0, -r * 1.25); ctx.lineTo(r, 0); ctx.lineTo(0, r * 1.25); ctx.lineTo(-r, 0); ctx.closePath() }
                else if (s.shape === "triangle") { ctx.moveTo(0, -r * 1.2); ctx.lineTo(r, r); ctx.lineTo(-r, r); ctx.closePath() }
                else if (s.shape === "arrow") { ctx.moveTo(0, -r * 1.3); ctx.lineTo(r, -r * .2); ctx.lineTo(r * .38, -r * .2); ctx.lineTo(r * .38, r * 1.2); ctx.lineTo(-r * .38, r * 1.2); ctx.lineTo(-r * .38, -r * .2); ctx.lineTo(-r, -r * .2); ctx.closePath() }
                ctx.lineWidth = Math.max(2.5, cell * .045)
                ctx.lineJoin = "round"; ctx.strokeStyle = card.ink; ctx.fillStyle = card.accent
                if (s.filled) ctx.fill()
                ctx.stroke(); ctx.restore()
            }
            if (s.corner >= 0) {
                var cornerX = [width * .12, width * .88, width * .88, width * .12][s.corner]
                var cornerY = [height * .12, height * .12, height * .88, height * .88][s.corner]
                ctx.beginPath(); ctx.arc(cornerX, cornerY, Math.max(3, width * .035), 0, Math.PI * 2); ctx.fillStyle = card.ink; ctx.fill()
            }
        }
    }
}
