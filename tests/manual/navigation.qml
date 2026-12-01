import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"

ApplicationWindow {
    id: app
    initialPage: Component { CardListPage { } }

    property var specs: [
        { url: "pages/ScanPage.qml", props: { scanCallback: function(text, format) { } } },
        { url: "pages/CardEditPage.qml", props: { cardId: 1 } },
        { url: "pages/CardPage.qml", props: { cardId: 1 } },
        { url: "pages/GroupsPage.qml", props: { } },
        { url: "pages/ImportExportPage.qml", props: { } },
        { url: "pages/SettingsPage.qml", props: { } },
        { url: "pages/AboutPage.qml", props: { } }
    ]
    property int index: 0

    function nextPage() {
        if (index >= specs.length) {
            console.log("NAV DONE");
            Qt.quit();
            return;
        }
        var spec = specs[index];
        var page = pageStack.push(Qt.resolvedUrl(spec.url), spec.props);
        console.log("NAV " + spec.url + " loaded=" + (page !== null)
                    + " depth=" + pageStack.depth);
        ++index;
        navTimer.restart();
    }

    Timer {
        id: navTimer
        interval: 800
        running: true
        onTriggered: app.nextPage()
    }
}
