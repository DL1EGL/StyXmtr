// The translation of the transcription (dsp/translation.h): JSON, tokenizer,
// placeholders, sentences, the way through English, and with the models of the
// development folder the translation itself.
#include <QtTest>

#include <string>
#include <vector>

#include "dsp/onnx_runtime.h"
#include "dsp/translation.h"

using namespace styxmtr::dsp::translation;

namespace {

std::string pairFolder(const std::string& pair) {
    return Translator(developmentModelDirs(), 2).folderOf(pair);
}

} // namespace

class TestTranslation : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // vocab.json and model.json: escapes, numbers, true/false.
    void jsonFlach() {
        const auto m = readFlatJson("{\"a\\\"b\": 3, \"\\u2581x\": 17 , \"\\ud83d\\ude00\": \"y\", \"int8\": true}");
        QCOMPARE(m.size(), std::size_t(4));
        QCOMPARE(m.at("a\"b"), std::string("3"));
        QCOMPARE(m.at("\xE2\x96\x81x"), std::string("17"));
        QCOMPARE(m.at("\xF0\x9F\x98\x80"), std::string("y"));
        QCOMPARE(m.at("int8"), std::string("true"));
        QVERIFY_THROWS_EXCEPTION(Error, readFlatJson("{\"a\": }"));
        QVERIFY_THROWS_EXCEPTION(Error, readFlatJson("[1]"));
    }

    // Callsigns, CQ, Q groups and locators come back as they were, whatever the
    // model does around them; a lost placeholder stays lost.
    void platzhalter() {
        const Protected p = protect("CQ CQ de DL1EGL, QSL via bureau, locator JN58td, 59 in Augsburg.");
        QCOMPARE(p.text, std::string("Z1 Z2 de Z3, Z4 via bureau, locator Z5, 59 in Augsburg."));
        QCOMPARE(p.originals, (std::vector<std::string>{"CQ", "CQ", "DL1EGL", "QSL", "JN58td"}));
        QCOMPARE(restore("Z1 Z2 von Z3, Z4 über das Büro, Locator Z5, 59 in Augsburg.", p),
                 std::string("CQ CQ von DL1EGL, QSL über das Büro, Locator JN58td, 59 in Augsburg."));
        QCOMPARE(restore("Z3 ruft Z9 und Z12, Z1x bleibt", p), std::string("DL1EGL ruft Z9 und Z12, Z1x bleibt"));
        // Ordinary words stay text.
        QCOMPARE(protect("Merci Jean, la QRO est bonne").text, std::string("Merci Jean, la Z1 est bonne"));
        QCOMPARE(protect("Ok Jean, ça va").originals.size(), std::size_t(0));
    }

    void saetze() {
        QCOMPARE(splitSentences("Bonjour. Ça va? Oui! Mais… bon"),
                 (std::vector<std::string>{"Bonjour.", "Ça va?", "Oui!", "Mais…", "bon"}));
        QCOMPARE(splitSentences("Il est 11.30 h, à 1.5 km."), (std::vector<std::string>{"Il est 11.30 h, à 1.5 km."}));
        QCOMPARE(splitSentences("  "), std::vector<std::string>{});
    }

    // Directly where there is a model, otherwise through English, else not at all.
    void weg() {
        auto has = [](const std::string& p) { return p == "fr-en" || p == "en-de" || p == "de-en"; };
        QCOMPARE(route("fr", "de", has), (std::vector<std::string>{"fr-en", "en-de"}));
        QCOMPARE(route("de", "en", has), (std::vector<std::string>{"de-en"}));
        QCOMPARE(route("de", "de", has), std::vector<std::string>{});
        QCOMPARE(route("it", "de", has), std::vector<std::string>{});
        QCOMPARE(route("fr", "en", has), (std::vector<std::string>{"fr-en"}));
    }

    // The tokenizer gives the ids of the reference (MarianTokenizer of transformers).
    void tokenWieReferenz() {
        if (!ortOk()) {
            QSKIP(qPrintable(QString::fromStdString(styxmtr::dsp::ort::runtime().error)));
        }
        const std::string folder = pairFolder("fr-de");
        if (folder.empty()) {
            QSKIP("Opus-MT fr-de fehlt (tools/export_opus_mt.py fr-de)");
        }
        const MarianModel model(folder, 2);
        const std::vector<std::int64_t> expected{1483, 35,  19, 2672, 2,    118, 77,  524, 18297, 325, 1804, 6576,
                                                 2,    355, 14, 2483, 2920, 42,  145, 344, 2365,  3,   0};
        QCOMPARE(model.sourceIds("Merci pour le contact, je vous reçois cinq neuf, mon locator est JN18."), expected);
    }

    // A sentence from the air: the callsign, CQ and the locator come through
    // unchanged, the rest is German.
    void uebersetztFranzoesisch() {
        if (!ortOk()) {
            QSKIP(qPrintable(QString::fromStdString(styxmtr::dsp::ort::runtime().error)));
        }
        if (pairFolder("fr-de").empty()) {
            QSKIP("Opus-MT fr-de fehlt (tools/export_opus_mt.py fr-de)");
        }
        Translator translator(developmentModelDirs(), 2);
        std::string why;
        const std::string text = translator.translate(
            "CQ CQ, ici F4ABC qui appelle sur le satellite. Mon locator est JN18du, merci.", "fr", "de", &why);
        qInfo() << QString::fromStdString(text);
        QVERIFY2(why.empty(), why.c_str());
        for (const char* kept : {"CQ CQ", "F4ABC", "JN18du", "Satellit"}) {
            QVERIFY2(text.find(kept) != std::string::npos, kept);
        }
        QCOMPARE(translator.translate("Hallo", "de", "de", &why), std::string());
        QVERIFY(why.empty());
        QCOMPARE(translator.translate("Hola", "xx", "de", &why), std::string());
        QVERIFY(!why.empty());
    }

private:
    static bool ortOk() { return styxmtr::dsp::ort::runtime().error.empty(); }
};

QTEST_GUILESS_MAIN(TestTranslation)
#include "tst_translation.moc"
