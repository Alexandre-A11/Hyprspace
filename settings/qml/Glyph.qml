import QtQuick
import QtQuick.Shapes

// Line icons drawn on a 24-unit grid. Decorative: the control carries the name.
Item {
    id: glyph
    property string name: ""
    property color color: Theme.ink
    readonly property var paths: ({
        overview: "M4 5h16v14H4z M4 10h16 M10 10v9",
        appearance: "M12 3a9 9 0 1 0 0 18a2 2 0 0 0 1.6-3.2a2 2 0 0 1 1.6-3.2H18a3 3 0 0 0 3-3C21 6.800 17 3 12 3z M8 10.500v.01 M12 7.500v.01 M16 10v.01",
        layout: "M3 5h18v14H3z M6 8h3v4H6z M10.500 8h3v4h-3z M15 8h3v4h-3z",
        workspaces: "M3 7h11v10H3z M17 8.500v7 M20.500 10v4",
        windows: "M3 4h11v9H3z M3 7h11 M10 16v4h11v-9h-4",
        animations: "M4 17C9 17 9 7 20 7 M16 3.500L20 7l-4 3.500",
        interactions: "M6 3l12 9l-5.500 1l3 6l-2.500 1.200l-3-6L6 18z",
        monitors: "M3 4h18v12H3z M9 20h6 M12 16v4",
        performance: "M4 17a8.500 8.500 0 1 1 16 0 M12 15l4-5",
        storage: "M5 4h11l3 3v13H5z M8 4v5h7V4 M8 20v-6h8v6",
        warning: "M12 4L21 20H3z M12 10v4.500 M12 17v.01",
        refresh: "M19 8a8 8 0 1 0 1 5 M20 3.500V8.500h-5",
        reset: "M5 8a8 8 0 1 1-1 5 M4 3.500V8.500h5",
        search: "M10.500 4a6.500 6.500 0 1 0 0 13a6.500 6.500 0 0 0 0-13z M15.500 15.500L20 20",
        light: "M12 8a4 4 0 1 0 0 8a4 4 0 0 0 0-8z M12 3v1.500 M12 19.500V21 M3 12h1.500 M19.500 12H21 M5.600 5.600l1 1 M17.400 17.400l1 1 M18.400 5.600l-1 1 M6.600 17.400l-1 1",
        dark: "M20 14.500A8.500 8.500 0 0 1 9.500 4a8.500 8.500 0 1 0 10.500 10.500z"
    })
    implicitWidth: 18
    implicitHeight: 18
    Shape {
        width: 24; height: 24
        scale: glyph.width / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: glyph.color
            strokeWidth: 1.8
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: glyph.paths[glyph.name] || "" }
        }
    }
}
