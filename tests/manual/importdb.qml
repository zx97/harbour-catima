import QtQuick 2.0
import Sailfish.Silica 1.0
ApplicationWindow {
    initialPage: Component { Page { } }
    Timer {
        interval: 300; running: true
        onTriggered: {
            var ok = CatimaIO.importFile("/home/defaultuser/db-source/Catima.db");
            var cards = CardStore.cards("", "", 0, "alpha", true);
            var card = cards.length > 0 ? cards[0] : null;
            console.log("IMPORTDB ok=" + ok + " count=" + cards.length
                        + " store=" + (card ? card.store : "")
                        + " group=" + (card ? CardStore.cardGroups(card.id).join(",") : "")
                        + " image=" + (card ? CardStore.imagePath(card.id, "front") !== "" : false));
            Qt.quit();
        }
    }
}
