import QtQuick
import com.enhancetech.absences
import "qrc:/qml/."

// Portée d'une modification : la séance, les suivantes de sa série ou toute la série
MyComboBox {
    required property SessionPlanner sessionPlanner
    property var info: ({ "total": 0 })
    // Sans dépendre de visible : faux dès que la boîte de dialogue se ferme
    readonly property bool wholeSeries: info.total > 1 && currentIndex > 0
    readonly property bool followingOnly: currentIndex === 1
    // Appels déjà faits parmi les séances concernées
    readonly property int markedCount: !wholeSeries ? 0 : (followingOnly ? info.followingMarked : info.totalMarked)
    visible: info.total > 1
    model: ["Cette séance seulement",
            "Cette séance et les suivantes (" + (info.following || 0) + ")",
            "Toute la série (" + info.total + " séances)"]
    function load(sessionId) {
        info = sessionPlanner.seriesInfo(sessionId)
        currentIndex = 0
    }
}
