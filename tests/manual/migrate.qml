import QtQuick 2.0
import Sailfish.Silica 1.0
ApplicationWindow {
    initialPage: Component { Page { } }
    Timer {
        interval: 300; running: true
        onTriggered: {
            var cards = CardStore.cards("", "", 0, "alpha", true);
            var card = cards.length > 0 ? cards[0] : null;
            var id = CardStore.saveCard({ "store": "After Migration", "cardId": "NEW1", "barcodeType": "" });
            console.log("MIGRATE count=" + cards.length
                        + " store=" + (card ? card.store : "")
                        + " enc=" + (card ? card.barcodeEncoding : "")
                        + " saved=" + id
                        + " search=" + CardStore.cards("fter", "", 1, "alpha", true).length);
            Qt.quit();
        }
    }
}
