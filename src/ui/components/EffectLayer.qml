import QtQuick

Item {
    id: root

    property string effect: "none"

    readonly property bool animating: effect !== "none"
                                     && Window.window !== null
                                     && Window.window.visible
                                     && Window.window.visibility !== Window.Minimized
                                     && Window.window.visibility !== Window.Hidden
                                     && Window.window.active

    visible: effect !== "none"
    clip: true

    // 确定性伪随机：避免每次重排闪烁，同时无需随机数状态
    function hash(index, seed) {
        const value = Math.sin(index * 12.9898 + seed * 78.233) * 43758.5453
        return value - Math.floor(value)
    }

    Loader {
        anchors.fill: parent
        active: root.effect !== "none"
        sourceComponent: root.effect === "aurora" ? auroraComponent
                       : root.effect === "shimmer" ? shimmerComponent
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
        id: shimmerComponent

        Item {
            anchors.fill: parent

            Rectangle {
                id: sweepA
                width: Math.max(root.width * 0.16, 120)
                height: root.height * 1.8
                x: -width * 2
                y: -root.height * 0.4
                rotation: 24
                opacity: Theme.effectShimmerOpacity
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.5; color: Theme.effectShimmerA }
                    GradientStop { position: 1.0; color: "transparent" }
                }

                NumberAnimation on x {
                    running: root.animating
                    loops: Animation.Infinite
                    from: -sweepA.width * 2
                    to: root.width * 1.25
                    duration: Theme.effectShimmerFast
                    easing.type: Easing.InOutQuad
                }
            }

            Rectangle {
                id: sweepB
                width: Math.max(root.width * 0.10, 80)
                height: root.height * 1.8
                x: -width * 2
                y: -root.height * 0.4
                rotation: 24
                opacity: Theme.effectShimmerOpacity
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: "transparent" }
                    GradientStop { position: 0.5; color: Theme.effectShimmerB }
                    GradientStop { position: 1.0; color: "transparent" }
                }

                NumberAnimation on x {
                    running: root.animating
                    loops: Animation.Infinite
                    from: -sweepB.width * 3
                    to: root.width * 1.3
                    duration: Theme.effectShimmerSlow
                    easing.type: Easing.InOutQuad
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

                    required property int index

                    readonly property real baseX: root.hash(index, 1)
                    readonly property real baseY: root.hash(index, 2)
                    readonly property real sizeSeed: root.hash(index, 3)
                    readonly property real twinkleSeed: root.hash(index, 4)
                    readonly property real starSize: 2 + Math.floor(sizeSeed * 3)
                    readonly property real peakOpacity:
                        Theme.effectStarOpacityMin
                        + twinkleSeed * (Theme.effectStarOpacityMax - Theme.effectStarOpacityMin)
                    readonly property int twinkleDuration:
                        Theme.effectStarTwinkleMin
                        + Math.round(twinkleSeed * (Theme.effectStarTwinkleMax - Theme.effectStarTwinkleMin))
                    readonly property int pauseDuration: Math.round(baseX * 1400)

                    x: baseX * root.width - starSize / 2
                    y: baseY * root.height - starSize / 2
                    width: starSize
                    height: starSize
                    radius: width / 2
                    color: Theme.effectStar
                    opacity: Theme.effectStarOpacityMin

                    SequentialAnimation {
                        running: root.animating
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
        }
    }
}
