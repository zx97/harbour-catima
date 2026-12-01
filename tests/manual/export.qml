import QtQuick 2.0
import Sailfish.Silica 1.0
ApplicationWindow {
    initialPage: Component { Page { } }
    Timer {
        interval: 300; running: true
        onTriggered: {
            var id = CardStore.saveCard({
                "store": "Transfer Store", "note": "Transfer note",
                "cardId": "TRANSFER", "barcodeType": "QR_CODE",
                "barcodeEncoding": "ISO-8859-1", "balance": "3.25",
                "balanceType": "EUR", "hasHeaderColor": true,
                "headerColorHex": "#123456"
            });
            CardStore.saveGroup("TransferGroup", 0);
            CardStore.setCardGroups(id, ["TransferGroup"]);
            var img = BarcodeRenderer.render("FRONT", "QR_CODE", 300, 150);
            CardStore.setImage(id, "front", img);
            var exported = CatimaIO.exportArchive("/home/defaultuser/transfer.zip");
            console.log("EXPORT id=" + id + " cards=" + CardStore.cardCount()
                        + " group=" + CardStore.cardGroups(id).join(",")
                        + " image=" + (CardStore.imagePath(id, "front") !== "")
                        + " exported=" + exported);
            Qt.quit();
        }
    }
}
