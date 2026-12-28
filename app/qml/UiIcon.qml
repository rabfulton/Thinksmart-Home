import QtQuick

Canvas {
    id: icon
    property string name: "arrow"
    property color tint: Theme.ink
    property real strokeWidth: 0
    implicitWidth: 24; implicitHeight: 24
    onNameChanged: requestPaint()
    onTintChanged: requestPaint()
    onStrokeWidthChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset(); c.scale(width / 24, height / 24)
        c.strokeStyle = tint; c.fillStyle = tint; c.lineWidth = strokeWidth>0 ? strokeWidth : 1.7
        c.lineCap = "round"; c.lineJoin = "round"
        function line(x,y,a,b) { c.moveTo(x,y); c.lineTo(a,b) }
        c.beginPath()
        switch(name) {
        case "lock": c.rect(5,10,14,11);c.moveTo(8,10);c.lineTo(8,6);c.arc(12,6,4,Math.PI,0);c.lineTo(16,10);line(12,14,12,17);break
        case "unlock": c.rect(5,10,14,11);c.moveTo(8,10);c.lineTo(8,6);c.arc(12,6,4,Math.PI,0);line(12,14,12,17);break
        case "cards": c.rect(9,4,12,17);c.moveTo(7,20);c.lineTo(3,5);c.lineTo(12,2);c.moveTo(15,9);c.lineTo(18,13);c.lineTo(15,17);c.lineTo(12,13);c.closePath();break
        case "puzzles": c.rect(3,3,18,18);line(9,3,9,21);line(15,3,15,21);line(3,9,21,9);line(3,15,21,15);break
        case "gamepad": c.lineWidth=strokeWidth>0 ? strokeWidth : 1.15;c.moveTo(7,6);c.lineTo(17,6);c.bezierCurveTo(22,6,24,20,19,18);c.lineTo(15,15);c.lineTo(9,15);c.lineTo(5,18);c.bezierCurveTo(0,20,2,6,7,6);line(6,9,6,13);line(4,11,8,11);c.moveTo(18,9);c.arc(17,9,1,0,Math.PI*2);c.moveTo(21,12);c.arc(20,12,1,0,Math.PI*2);break
        case "aquarium": c.moveTo(21,12);c.quadraticCurveTo(15,5,8,10);c.lineTo(3,6);c.lineTo(4.5,12);c.lineTo(3,18);c.lineTo(8,14);c.quadraticCurveTo(15,19,21,12);c.moveTo(17.5,11);c.arc(16.7,11,0.8,0,Math.PI*2);break
        case "call": c.moveTo(5,3);c.lineTo(9,3);c.lineTo(11,8);c.lineTo(8,10);c.quadraticCurveTo(10,14,14,16);c.lineTo(16,13);c.lineTo(21,15);c.lineTo(21,19);c.quadraticCurveTo(20,23,15,20);c.quadraticCurveTo(5,15,3,7);c.quadraticCurveTo(2,3,5,3);break
        case "camera": c.rect(2,5,13,14);line(15,9,22,5);line(22,5,22,19);line(22,19,15,15);break
        case "news": c.lineWidth=0.65; c.rect(3,3,18,18); c.rect(6,6,5,6); line(14,6,18,6); line(14,9,18,9); line(6,15,18,15); line(6,18,18,18); break
        case "filter": line(3,5,21,5); line(21,5,14,13); line(14,13,14,20); line(14,20,10,22); line(10,22,10,13); line(10,13,3,5); break
        case "more": for(let i=0;i<3;i++){c.moveTo(13.2,5+i*7);c.arc(12,5+i*7,1.2,0,Math.PI*2)}break
        case "tv": c.lineWidth = 1.25; c.rect(2,4,20,14); line(7,22,10,18); line(14,18,17,22); break
        case "cast": c.lineWidth=1.25; c.moveTo(3,9);c.lineTo(3,4);c.lineTo(22,4);c.lineTo(22,19);c.lineTo(15,19);c.moveTo(3,12);c.arc(3,21,9,-Math.PI/2,0);c.moveTo(3,16);c.arc(3,21,5,-Math.PI/2,0);c.moveTo(4,21);c.arc(3,21,1,0,Math.PI*2);break
        case "star": for(let i=0;i<10;i++){const a=-Math.PI/2+i*Math.PI/5,r=i%2?4:9;const x=12+Math.cos(a)*r,y=12+Math.sin(a)*r;if(i===0)c.moveTo(x,y);else c.lineTo(x,y)}c.closePath(); break
        case "wifi": c.arc(12,20,17,-2.15,-0.99); c.moveTo(5,10); c.arc(12,20,12,-2.15,-0.99); c.moveTo(8,15); c.arc(12,20,7,-2.15,-0.99); c.moveTo(13,20); c.arc(12,20,1,0,Math.PI*2); break
        case "trash": line(4,6,20,6); line(9,3,15,3); line(6,6,7,21); line(7,21,17,21); line(17,21,18,6); line(10,10,10,17); line(14,10,14,17); break
        case "notes": c.rect(5,3,14,18); line(8,8,16,8); line(8,12,16,12); line(8,16,13,16); break
        case "alarm": c.arc(12,13,8,0,Math.PI*2); line(12,8,12,13); line(12,13,16,15); line(3,5,6,2); line(18,2,21,5); break
        case "bluetooth": line(12,2,12,22); line(12,2,19,8); line(19,8,5,18); line(5,6,19,16); line(19,16,12,22); break
        case "next": line(17,5,17,19); c.moveTo(5,5); c.lineTo(14,12); c.lineTo(5,19); c.closePath(); break
        case "previous": line(7,5,7,19); c.moveTo(19,5); c.lineTo(10,12); c.lineTo(19,19); c.closePath(); break
        case "moon": c.arc(12,12,8,0.35,5.1); c.quadraticCurveTo(7,9,12,4); break
        case "power": c.arc(12,13,8,-0.8,3.95); line(12,2,12,11); break
        case "settings":
            for (let i = 0; i < 32; i++) {
                const angle = -Math.PI / 2 + i * Math.PI / 16
                const radius = i % 4 < 2 ? 9.5 : 7.5
                const x = 12 + Math.cos(angle) * radius, y = 12 + Math.sin(angle) * radius
                if (i === 0) c.moveTo(x,y); else c.lineTo(x,y)
            }
            c.closePath(); c.moveTo(15,12); c.arc(12,12,3,0,Math.PI*2)
            break
        case "radio":
            c.lineWidth = 0.5
            c.moveTo(4,8); c.lineTo(20,8); c.quadraticCurveTo(22,8,22,10)
            c.lineTo(22,19); c.quadraticCurveTo(22,21,20,21)
            c.lineTo(4,21); c.quadraticCurveTo(2,21,2,19)
            c.lineTo(2,10); c.quadraticCurveTo(2,8,4,8)
            line(5,8,17,3)
            c.moveTo(11,15); c.arc(8,15,3,0,Math.PI*2)
            line(14,12,19,12); line(16,11,16,13); line(14,17,19,17)
            break
        case "music":
            c.lineWidth = 0.5
            line(8,18,8,6); line(8,6,20,3); line(8,9,20,6); line(20,3,20,15)
            c.moveTo(8,18); c.arc(5,18,3,0,Math.PI*2)
            c.moveTo(20,15); c.arc(17,15,3,0,Math.PI*2)
            break
        case "weather": c.moveTo(5,18); c.bezierCurveTo(-1,16,3,9,7,11); c.bezierCurveTo(7,3,18,3,18,11); c.bezierCurveTo(24,11,24,18,18,18); line(18,18,5,18); break
        case "solar": c.moveTo(16,7); c.arc(12,7,4,0,Math.PI*2); line(12,0,12,1); line(4,3,5,4); line(19,3,20,2); c.rect(3,14,18,8); line(9,14,9,22); line(15,14,15,22); line(3,18,21,18); break
        case "video":
            c.lineWidth = 0.5
            c.rect(2,3,20,5)
            line(6,3,3,8); line(11,3,8,8); line(16,3,13,8); line(21,3,18,8)
            c.moveTo(2,8); c.lineTo(2,19); c.quadraticCurveTo(2,21,4,21)
            c.lineTo(20,21); c.quadraticCurveTo(22,21,22,19); c.lineTo(22,8)
            line(5,13,19,13); line(5,17,11,17); line(15,17,19,17)
            break
        case "voice": line(3,10,3,14); line(7,6,7,18); line(12,3,12,21); line(17,6,17,18); line(21,10,21,14); break
        case "play": c.moveTo(7,4); c.lineTo(20,12); c.lineTo(7,20); c.closePath(); break
        case "pause": line(8,5,8,19); line(16,5,16,19); c.lineWidth = 3; break
        case "stop": c.rect(6,6,12,12); break
        case "volume": c.moveTo(3,9); c.lineTo(7,9); c.lineTo(12,4); c.lineTo(12,20); c.lineTo(7,15); c.lineTo(3,15); c.closePath(); c.moveTo(16,7); c.quadraticCurveTo(22,12,16,17); break
        case "add": line(12,5,12,19); line(5,12,19,12); break
        case "refresh": c.moveTo(20,9); c.arc(12,12,8,-0.4,Math.PI*1.6); line(20,3,20,9); line(14,9,20,9); break
        case "close": line(6,6,18,18); line(18,6,6,18); break
        case "book": c.lineWidth=0.8; c.moveTo(12,5);c.bezierCurveTo(8,2,3,3,2,4);c.lineTo(2,20);c.bezierCurveTo(6,18,9,19,12,21);c.bezierCurveTo(15,19,18,18,22,20);c.lineTo(22,4);c.bezierCurveTo(18,2,15,3,12,5);line(12,5,12,21);line(5,8,9,9);line(15,9,19,8);line(5,12,9,13);line(15,13,19,12); break
        case "back": line(16,5,9,12); line(9,12,16,19); break
        case "forward": line(8,5,15,12); line(15,12,8,19); break
        case "palette": c.moveTo(20,12); c.arc(12,12,9,0,Math.PI*2); c.moveTo(10,7); c.arc(9,7,1,0,Math.PI*2); c.moveTo(17,10); c.arc(16,10,1,0,Math.PI*2); c.moveTo(9,16); c.arc(8,16,1,0,Math.PI*2); break
        default: line(5,12,19,12); line(13,6,19,12); line(19,12,13,18)
        }
        c.stroke()
    }
}
