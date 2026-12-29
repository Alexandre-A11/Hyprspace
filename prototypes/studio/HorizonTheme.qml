import QtQuick

QtObject {
    property bool dark: true
    readonly property string family: "Noto Sans"
    readonly property int body: 14
    readonly property int caption: 12
    readonly property int heading: 24
    readonly property int unit: 4
    readonly property int radius: 8
    readonly property color base: dark ? "#101522" : "#ffffff"
    readonly property color panel: dark ? "#161d2c" : "#f4f6fa"
    readonly property color ink: dark ? "#f2f4ff" : "#141e32"
    readonly property color secondary: dark ? "#b1bed5" : "#505f77"
    readonly property color line: dark ? "#313c51" : "#dbe1eb"
    readonly property color edge: dark ? "#8291ab" : "#75829a"
    readonly property color accent: dark ? "#bda9ff" : "#5140b7"
    readonly property color accentInk: dark ? "#171333" : "#ffffff"
    readonly property color selected: dark ? "#30294c" : "#ece9ff"
    readonly property color focus: dark ? "#84ceff" : "#095ab6"
}
