pragma Singleton
import QtQuick

// Couleurs de l'application, en clair et en sombre (choix dans les préférences)
QtObject {
    // Couleurs claires imposées (ex. export PDF des graphiques)
    property bool forceLight: false
    readonly property bool dark: !forceLight && (preferences.theme === "dark"
                                 || (preferences.theme === "system" && Application.styleHints.colorScheme === Qt.Dark))

    // Couleur principale : texte et bordures, puis fonds (avec accentText par-dessus)
    readonly property color accent: dark ? "#6cb8f5" : "#0078d4"
    readonly property color accentStrong: dark ? "#a3d3fa" : "#005a9e"
    readonly property color accentFill: dark ? "#0f6cbd" : "#0078d4"
    readonly property color accentFillStrong: dark ? "#0a4a82" : "#005a9e"
    readonly property color accentText: "#ffffff"

    // Dégradé des en-têtes
    readonly property color gradientTop: dark ? "#0a4a82" : "#0aabff"
    readonly property color background: dark ? "#1c1b1f" : "#fffbfe"

    // Fonds
    readonly property color surface: dark ? "#26252a" : "#ffffff"
    readonly property color surfaceAlt: dark ? "#323138" : "#f0f0f0"
    readonly property color surfaceDim: dark ? "#1f1e22" : "#f5f5f5"
    readonly property color track: dark ? "#3a3941" : "#eef3f8"
    readonly property color hover: dark ? "#2d4358" : "#e5f1fb"
    readonly property color current: dark ? "#1f4a6e" : "#cce4f7"
    readonly property color selection: dark ? "#1d5a85" : "#87cefa"

    // Voile derrière les boîtes de dialogue
    readonly property color dim: "#99000000"

    // Textes
    readonly property color text: dark ? "#e6e1e5" : "#000000"
    readonly property color textMuted: dark ? "#bdb8bf" : "#555555"
    readonly property color textFaint: dark ? "#9a959c" : "#757575"

    // Bordures et éléments inactifs
    readonly property color border: dark ? "#4a4850" : "#d0d0d0"
    readonly property color gridLine: dark ? "#3d3b42" : "#e0e0e0"
    readonly property color disabled: dark ? "#66636b" : "#c0c0c0"

    // États de présence et niveaux d'alerte ; statusText : texte sur ces couleurs
    readonly property color present: dark ? "#81c784" : "#2e7d32"
    readonly property color absent: dark ? "#ff8a80" : "#c62828"
    readonly property color late: dark ? "#ffb74d" : "#ef6c00"
    readonly property color excused: dark ? "#90caf9" : "#1565c0"
    readonly property color unmarked: dark ? "#8a868d" : "#9e9e9e"
    readonly property color statusText: dark ? "#1c1b1f" : "#ffffff"
    readonly property color danger: absent
    readonly property color warning: late

    // Fonds correspondants
    readonly property color warningSurface: dark ? "#3d3220" : "#fff8e1"
    readonly property color dayOffSurface: dark ? "#47282b" : "#fde7e9"
    readonly property color levelOk: dark ? "#24402a" : "#d0f5d0"
    readonly property color levelWarning: dark ? "#54401c" : "#ffe5b4"
    readonly property color levelCritical: dark ? "#562a2c" : "#f8e0e0"
}
