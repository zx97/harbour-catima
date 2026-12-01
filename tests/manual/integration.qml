/*
 * In-app integration test, run with:
 *   CATIMA_DATA_DIR=/home/defaultuser/catima-it-data \
 *   CATIMA_QML_PATH=/home/defaultuser/catima-src/qml/test-integration.qml \
 *   ./harbour-catima
 *
 * Results are printed as "TEST PASS/FAIL" on stderr/journal.
 */
import QtQuick 2.0
import Sailfish.Silica 1.0

ApplicationWindow {
    id: app
    initialPage: Component { Page { } }

    property int passed: 0
    property int failed: 0

    function check(name, condition) {
        if (condition) {
            ++passed;
            console.log("TEST PASS " + name);
        } else {
            ++failed;
            console.log("TEST FAIL " + name);
        }
    }

    function runTests() {
        console.log("TEST DATA " + CardStore.databasePath());

        check("empty database", CardStore.cardCount() === 0);

        var card = {
            "store": "Test Store",
            "note": "Hello, \"world\"",
            "cardId": "12345",
            "barcodeType": "QR_CODE",
            "barcodeEncoding": "ISO-8859-1",
            "balance": "12.50",
            "balanceType": "EUR",
            "hasHeaderColor": true,
            "headerColorHex": "#123456"
        };
        var id = CardStore.saveCard(card);
        check("save card", id > 0);
        check("card count", CardStore.cardCount() === 1);
        var saved = CardStore.card(id);
        check("store value", saved.store === "Test Store");
        check("balance value", saved.balance === "12.50");
        check("colour value", saved.headerColorHex === "#123456");
        check("barcode value", saved.barcodeValue === "12345");

        check("search suffix", CardStore.cards("tore", "", 1, "alpha", true).length === 1);
        check("search note", CardStore.cards("ello", "", 1, "alpha", true).length === 1);
        check("search miss", CardStore.cards("zzzz", "", 1, "alpha", true).length === 0);

        check("save group", CardStore.saveGroup("Food", 0));
        check("set groups", CardStore.setCardGroups(id, ["Food"]));
        check("read groups", CardStore.cardGroups(id).join(",") === "Food");
        check("group filter", CardStore.cards("", "Food", 1, "alpha", true).length === 1);
        check("group count", CardStore.groupCardCount("Food") === 1);

        check("star", CardStore.setStar(id, true) && CardStore.card(id).starStatus === 1);
        check("archive", CardStore.setArchived(id, true) && CardStore.card(id).archiveStatus === 1);
        check("archive filter", CardStore.cards("", "", 2, "alpha", true).length === 1);
        check("unarchive", CardStore.setArchived(id, false));

        var imagePath = BarcodeRenderer.render("FRONT-IMAGE", "QR_CODE", 400, 200);
        check("render image", imagePath !== "");
        check("set image", CardStore.setImage(id, "front", imagePath));
        check("image path", CardStore.imagePath(id, "front") !== "");

        var formats = [
            { f: "AZTEC", v: "HELLO AZTEC" },
            { f: "CODABAR", v: "123456" },
            { f: "CODE_39", v: "HELLO39" },
            { f: "CODE_93", v: "HELLO93" },
            { f: "CODE_128", v: "HELLO-128" },
            { f: "DATA_MATRIX", v: "HELLO DM" },
            { f: "EAN_8", v: "96385074" },
            { f: "EAN_13", v: "5901234123457" },
            { f: "ITF", v: "123456" },
            { f: "PDF_417", v: "HELLO PDF417" },
            { f: "QR_CODE", v: "https://catima.app/share#store%3DTest" },
            { f: "UPC_A", v: "036000291452" },
            { f: "UPC_E", v: "01234565" }
        ];
        for (var i = 0; i < formats.length; ++i) {
            var fmt = formats[i];
            var path = BarcodeRenderer.render(fmt.v, fmt.f, 1000, 600);
            check("render " + fmt.f, path !== "");
            var decoded = BarcodeDecoder.decodeImage(path);
            check("decode " + fmt.f, decoded.length > 0);
            if (decoded.length > 0) {
                var textOk = fmt.f === "UPC_E" ? decoded[0].text.length === 13
                                               : decoded[0].text === fmt.v;
                check("text " + fmt.f, textOk);
            }
        }

        var zip = "/home/defaultuser/catima-it.zip";
        check("export archive", CatimaIO.exportArchive(zip));
        var beforeImport = CardStore.cardCount();
        check("import archive", CatimaIO.importFile(zip));
        check("import dedup", CardStore.cardCount() === beforeImport);

        check("delete card", CardStore.deleteCard(id) && CardStore.cardCount() === 0);
        check("reimport archive", CatimaIO.importFile(zip) && CardStore.cardCount() === 1);
        var restored = CardStore.cards("", "", 0, "alpha", true);
        check("restored card", restored.length === 1);
        if (restored.length === 1) {
            var restoredId = restored[0].id;
            check("restored image", CardStore.imagePath(restoredId, "front") !== "");
            check("restored group", CardStore.cardGroups(restoredId).join(",") === "Food");

            var url = CatimaIO.shareUrl(restoredId);
            check("share url", url.indexOf("https://catima.app/share#") === 0);
            var parsed = CatimaIO.parseShareUrl(url);
            check("parse share url", parsed.store === "Test Store"
                  && parsed.cardId === "12345");
            var beforeUrl = CardStore.cardCount();
            check("import share url", CatimaIO.importShareUrl(url) > 0);
            check("share url count", CardStore.cardCount() === beforeUrl + 1);
        }

        var keep = AppSettings.keepScreenOn;
        AppSettings.keepScreenOn = !keep;
        check("settings", AppSettings.keepScreenOn === !keep);
        AppSettings.keepScreenOn = keep;

        console.log("TEST SUMMARY pass=" + passed + " fail=" + failed);
        Qt.quit();
    }

    Timer {
        interval: 300
        running: true
        onTriggered: app.runTests()
    }
}
