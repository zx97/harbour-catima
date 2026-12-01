import QtQuick 2.0
import Sailfish.Silica 1.0
ApplicationWindow {
    initialPage: Component { Page { } }
    Timer {
        interval: 300; running: true
        onTriggered: {
            var ok2 = CatimaIO.importFile("/home/defaultuser/catima-v2.csv");
            var ok1 = CatimaIO.importFile("/home/defaultuser/catima-v1.csv");
            var okDb = CatimaIO.importFile("/home/defaultuser/legacy.db");
            var cards = CardStore.cards("", "", 0, "alpha", true);
            var csvCard = CatimaIO.parseShareUrl("https://catima.app/share#store%3DGrocery%2BStore%26note%3DQuite%2Bnecessary%26balance%3D150%26cardid%3Ddhd%26barcodetype%3DAZTEC%26headercolor%3D-9977996");
            console.log("IMPORTS v2=" + ok2 + " v1=" + ok1 + " db=" + okDb
                        + " count=" + cards.length
                        + " csvUrlStore=" + csvCard.store
                        + " csvUrlNote=" + csvCard.note
                        + " csvUrlType=" + csvCard.barcodeType);
            for (var i = 0; i < cards.length; ++i) {
                console.log("CARD " + cards[i].id + " " + cards[i].store
                            + " enc=" + cards[i].barcodeEncoding
                            + " note=" + cards[i].note.replace(/\n/g, "\\n")
                            + " groups=" + CardStore.cardGroups(cards[i].id).join(","));
            }
            Qt.quit();
        }
    }
}
