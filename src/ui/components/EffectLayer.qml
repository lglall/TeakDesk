import QtQuick

Item {
    id: root

    property string effect: "none"
    property bool moving: false
    // 显式拖动/缩放状态（BaseWindow.windowMoving）：Windows 系统移动循环阻塞事件派发，x/y 监听收不到
    property bool hostMoving: false

    // 性能白名单：仅当特效开启、窗口可见/非最小化/非隐藏且为活动窗口时才运行动画；
    // 动画未 running 时 Qt 禁止 setPaused(true)，paused 必须同时绑定 running
    readonly property var hostWindow: Window.window
    readonly property bool animating: effect !== "none"
                                     && hostWindow !== null
                                     && hostWindow.visible
                                     && hostWindow.visibility !== Window.Minimized
                                     && hostWindow.visibility !== Window.Hidden
                                     && hostWindow.active
    readonly property bool pauseRequested: root.moving || root.hostMoving

    visible: effect !== "none"
    clip: true

    // 窗口拖动会触发持续重绘：位置变化时立即暂停动画，250ms 单次 Timer 去抖后从原进度恢复
    function pauseDuringMove() {
        moving = true
        moveSettle.restart()
    }

    Timer {
        id: moveSettle
        interval: 250
        repeat: false
        onTriggered: root.moving = false
    }

    Connections {
        target: root.hostWindow
        function onXChanged() { root.pauseDuringMove() }
        function onYChanged() { root.pauseDuringMove() }
    }

    Loader {
        anchors.fill: parent
        active: root.effect !== "none"
        sourceComponent: root.effect === "aurora" ? auroraComponent
                       : root.effect === "starlight" ? starlightComponent
                       : null
    }

    Component {
        id: auroraComponent

        Item {
            anchors.fill: parent

            Rectangle {
                id: auroraBeamA
                width: Math.max(root.width * 0.42, 480)
                height: root.height * 2.2
                x: -root.width * 0.35
                y: -root.height * 0.55
                rotation: -18
                opacity: Theme.effectAuroraOpacity
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.5; color: Theme.effectAuroraA }
                    GradientStop { position: 1.0; color: "transparent" }
                }

                SequentialAnimation {
                    running: root.animating
                    paused: root.pauseRequested && running
                    loops: Animation.Infinite
                    NumberAnimation {
                        target: auroraBeamA
                        property: "x"
                        from: -root.width * 0.45
                        to: root.width * 0.10
                        duration: Theme.effectAuroraSlow
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation {
                        target: auroraBeamA
                        property: "x"
                        from: root.width * 0.10
                        to: -root.width * 0.45
                        duration: Theme.effectAuroraSlow
                        easing.type: Easing.InOutSine
                    }
                }
            }

            Rectangle {
                id: auroraBeamB
                width: Math.max(root.width * 0.36, 420)
                height: root.height * 2.2
                x: root.width * 0.05
                y: -root.height * 0.55
                rotation: -8
                opacity: Theme.effectAuroraOpacity
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.5; color: Theme.effectAuroraB }
                    GradientStop { position: 1.0; color: "transparent" }
                }

                SequentialAnimation {
                    running: root.animating
                    paused: root.pauseRequested && running
                    loops: Animation.Infinite
                    NumberAnimation {
                        target: auroraBeamB
                        property: "x"
                        from: root.width * 0.02
                        to: root.width * 0.50
                        duration: Theme.effectAuroraMid
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation {
                        target: auroraBeamB
                        property: "x"
                        from: root.width * 0.50
                        to: root.width * 0.02
                        duration: Theme.effectAuroraMid
                        easing.type: Easing.InOutSine
                    }
                }
            }

            Rectangle {
                id: auroraBeamC
                width: Math.max(root.width * 0.38, 440)
                height: root.height * 2.2
                x: -root.width * 0.10
                y: -root.height * 0.55
                rotation: 7
                opacity: Theme.effectAuroraOpacity
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.5; color: Theme.effectAuroraC }
                    GradientStop { position: 1.0; color: "transparent" }
                }

                SequentialAnimation {
                    running: root.animating
                    paused: root.pauseRequested && running
                    loops: Animation.Infinite
                    NumberAnimation {
                        target: auroraBeamC
                        property: "x"
                        from: -root.width * 0.20
                        to: root.width * 0.35
                        duration: Theme.effectAuroraSlow
                        easing.type: Easing.InOutSine
                    }
                    NumberAnimation {
                        target: auroraBeamC
                        property: "x"
                        from: root.width * 0.35
                        to: -root.width * 0.20
                        duration: Theme.effectAuroraSlow
                        easing.type: Easing.InOutSine
                    }
                }
            }
        }
    }

    Component {
        id: starlightComponent

        Item {
            anchors.fill: parent

            Repeater {
                model: 28

                delegate: Rectangle {
                    id: star

                    // 仅创建时随机一次：每次启动/开启特效星图不同，运行期间保持稳定避免闪烁
                    readonly property real baseX: Math.random()
                    readonly property real baseY: Math.random()
                    readonly property real sizeSeed: Math.random()
                    readonly property real twinkleSeed: Math.random()
                    readonly property real starSize: 3 + Math.floor(sizeSeed * 3)
                    readonly property real peakOpacity:
                        Theme.effectStarOpacityMin
                        + twinkleSeed * (Theme.effectStarOpacityMax - Theme.effectStarOpacityMin)
                    readonly property int twinkleDuration:
                        Theme.effectStarTwinkleMin
                        + Math.round(twinkleSeed * (Theme.effectStarTwinkleMax - Theme.effectStarTwinkleMin))
                    readonly property int pauseDuration: Math.round(baseX * 1400)
                    readonly property bool hasGlint: starSize >= 5
                    readonly property real glintLength: starSize * 3

                    x: baseX * root.width - starSize / 2
                    y: baseY * root.height - starSize / 2
                    width: starSize
                    height: starSize
                    radius: width / 2
                    color: Theme.effectStar
                    opacity: Theme.effectStarOpacityMin

                    // 5px 大星点带 4 向星芒：作为子项随星点透明度同步呼吸，无需额外动画对象
                    Rectangle {
                        visible: star.hasGlint
                        x: (star.width - star.glintLength) / 2
                        y: star.height / 2 - height / 2
                        width: star.glintLength
                        height: 1
                        radius: height / 2
                        opacity: 0.85
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: "transparent" }
                            GradientStop { position: 0.5; color: Theme.effectStar }
                            GradientStop { position: 1.0; color: "transparent" }
                        }
                    }
                    Rectangle {
                        visible: star.hasGlint
                        x: star.width / 2 - width / 2
                        y: (star.height - star.glintLength) / 2
                        width: 1
                        height: star.glintLength
                        radius: width / 2
                        opacity: 0.85
                        gradient: Gradient {
                            orientation: Gradient.Vertical
                            GradientStop { position: 0.0; color: "transparent" }
                            GradientStop { position: 0.5; color: Theme.effectStar }
                            GradientStop { position: 1.0; color: "transparent" }
                        }
                    }

                    SequentialAnimation {
                        running: root.animating
                        paused: root.pauseRequested && running
                        loops: Animation.Infinite

                        PauseAnimation {
                            duration: star.pauseDuration
                        }
                        NumberAnimation {
                            target: star
                            property: "opacity"
                            from: Theme.effectStarOpacityMin
                            to: star.peakOpacity
                            duration: star.twinkleDuration
                            easing.type: Easing.InOutSine
                        }
                        NumberAnimation {
                            target: star
                            property: "opacity"
                            from: star.peakOpacity
                            to: Theme.effectStarOpacityMin
                            duration: star.twinkleDuration
                            easing.type: Easing.InOutSine
                        }
                    }
                }
            }

            // 偶发流星：单颗串行（不并现），每颗随机大小/起点/角度/间隔；参数只在两次飞行之间（动画停止时）重掷
            Rectangle {
                id: meteor

                property bool isBig: true
                property real startX: 0
                property real startY: 0
                property real angleDeg: -16
                property real trailLength: 90
                property real peakOpacity: 0
                property int flyDuration: 1600
                property int idleDuration: 7000
                readonly property real slope: -Math.tan(angleDeg * Math.PI / 180)
                readonly property real travel: root.width * 0.9 + trailLength

                function reroll() {
                    const big = Math.random() > 0.5
                    const lenSeed = Math.random()
                    const pathSeed = Math.random()
                    const angleSeed = Math.random()
                    isBig = big
                    trailLength = big ? 130 + Math.round(lenSeed * 30) : 70 + Math.round(lenSeed * 30)
                    angleDeg = -(16 + angleSeed * 14)
                    flyDuration = big ? 1900 + Math.round(pathSeed * 500) : 1400 + Math.round(pathSeed * 400)
                    peakOpacity = big ? Theme.effectMeteorOpacity : Theme.effectMeteorOpacity * 0.65
                    startX = root.width * (0.55 + pathSeed * 0.55)
                    startY = root.height * (0.06 + lenSeed * 0.22)
                    idleDuration = 6000 + Math.round(Math.random() * 9000)
                    x = startX
                    y = startY
                    opacity = 0
                }

                function syncRunning() {
                    if (root.animating) {
                        if (!passAnim.running) {
                            reroll()
                            passAnim.restart()
                        }
                    } else if (passAnim.running) {
                        passAnim.stop()
                    }
                }

                function kick() {
                    if (root.animating && !passAnim.running)
                        passAnim.restart()
                }

                width: trailLength
                height: isBig ? 2.5 : 2
                radius: height / 2
                rotation: angleDeg
                opacity: 0
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Theme.effectMeteor }
                    GradientStop { position: 1.0; color: "transparent" }
                }

                SequentialAnimation {
                    id: passAnim
                    loops: 1
                    paused: root.pauseRequested && running

                    onFinished: {
                        if (root.animating) {
                            meteor.reroll()
                            Qt.callLater(meteor.kick)
                        }
                    }

                    PauseAnimation {
                        duration: meteor.idleDuration
                    }
                    ParallelAnimation {
                        NumberAnimation {
                            target: meteor
                            property: "x"
                            from: meteor.startX
                            to: meteor.startX - meteor.travel
                            duration: meteor.flyDuration
                            easing.type: Easing.Linear
                        }
                        NumberAnimation {
                            target: meteor
                            property: "y"
                            from: meteor.startY
                            to: meteor.startY + meteor.travel * meteor.slope
                            duration: meteor.flyDuration
                            easing.type: Easing.Linear
                        }
                        SequentialAnimation {
                            NumberAnimation {
                                target: meteor
                                property: "opacity"
                                from: 0
                                to: meteor.peakOpacity
                                duration: meteor.flyDuration * 0.25
                                easing.type: Easing.OutQuad
                            }
                            NumberAnimation {
                                target: meteor
                                property: "opacity"
                                from: meteor.peakOpacity
                                to: 0
                                duration: meteor.flyDuration * 0.75
                                easing.type: Easing.InQuad
                            }
                        }
                    }
                }

                Connections {
                    target: root
                    function onAnimatingChanged() { meteor.syncRunning() }
                }

                Component.onCompleted: meteor.syncRunning()
            }
        }
    }
}
