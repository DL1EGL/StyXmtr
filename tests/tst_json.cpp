// JSON like Python: numbers, text, order, int vs. float.
// The reference values come from Python 3.13 (json.dumps, repr).
#include <QtTest>

#include "wire/json.h"

using styxmtr::wire::parseJson;
using styxmtr::wire::pythonFloatRepr;
using styxmtr::wire::Value;
using styxmtr::wire::writeJson;

class TestJson : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void kommazahlen_wie_python_repr() {
        const struct {
            double value;
            const char* expected;
        } cases[] = {
            {0.0, "0.0"},
            {-0.0, "-0.0"},
            {1.0, "1.0"},
            {0.5, "0.5"},
            {12.5, "12.5"},
            {1e+16, "1e+16"},
            {1000000000000000.0, "1000000000000000.0"},
            {9999999999999998.0, "9999999999999998.0"},
            {0.0001, "0.0001"},
            {1e-05, "1e-05"},
            {1.5e-07, "1.5e-07"},
            {123456789.123, "123456789.123"},
            {10489750000.0, "10489750000.0"},
            {1762900000.5, "1762900000.5"},
            {-80.5, "-80.5"},
            {3.141592653589793, "3.141592653589793"},
            {1e+300, "1e+300"},
            {2.2250738585072014e-308, "2.2250738585072014e-308"},
            {5e-324, "5e-324"},
            {0.1, "0.1"},
            {100.0, "100.0"},
            {1e+22, "1e+22"},
            {-1.5e-10, "-1.5e-10"},
            {37.5, "37.5"},
            {0.00012345, "0.00012345"},
        };
        for (const auto& c : cases) {
            QCOMPARE(QString::fromStdString(pythonFloatRepr(c.value)), QString(c.expected));
        }
    }

    void text_mit_escapes_wie_python() {
        Value map = Value::map();
        map.set("a", Value::string("x\"y\\z\n\t\x01\x7f\xc3\xa4\xc3\xb6\xe2\x82\xac\xf0\x9f\x98\x80"));
        const std::string expected =
            "{\"a\":\"x\\\"y\\\\z\\n\\t\\u0001\x7f\xc3\xa4\xc3\xb6\xe2\x82\xac\xf0\x9f\x98\x80\"}";
        QCOMPARE(writeJson(map), expected);
        QCOMPARE(parseJson(expected), map);
    }

    void ganze_zahl_und_kommazahl_bleiben_getrennt() {
        const Value parsed = parseJson("[60, 60.0, -3, 1e3, 10489620000]");
        QCOMPARE(parsed.items()[0].kind(), Value::Kind::Int);
        QCOMPARE(parsed.items()[1].kind(), Value::Kind::Float);
        QCOMPARE(parsed.items()[2].asInt(), std::int64_t(-3));
        QCOMPARE(parsed.items()[3].kind(), Value::Kind::Float);
        QCOMPARE(parsed.items()[4].asInt(), std::int64_t(10489620000));
        QCOMPARE(writeJson(parsed), std::string("[60,60.0,-3,1000.0,10489620000]"));
    }

    void reihenfolge_der_schluessel_bleibt() {
        const std::string text = "{\"z\":1,\"a\":2,\"m\":{\"y\":null,\"b\":true}}";
        QCOMPARE(writeJson(parseJson(text)), text);
    }

    void unicode_escapes_und_ersatzpaare() {
        const Value parsed = parseJson("\"\\u00e4\\ud83d\\ude00\"");
        QCOMPARE(parsed.asString(), std::string("\xc3\xa4\xf0\x9f\x98\x80"));
    }

    void nan_und_unendlich_wie_python() {
        QCOMPARE(writeJson(parseJson("[NaN,Infinity,-Infinity]")), std::string("[NaN,Infinity,-Infinity]"));
    }

    void kaputtes_json_wird_abgelehnt() {
        QVERIFY_THROWS_EXCEPTION(styxmtr::wire::JsonError, parseJson("{\"a\":}"));
        QVERIFY_THROWS_EXCEPTION(styxmtr::wire::JsonError, parseJson("[1,2"));
        QVERIFY_THROWS_EXCEPTION(styxmtr::wire::JsonError, parseJson("{} x"));
    }
};

QTEST_GUILESS_MAIN(TestJson)
#include "tst_json.moc"
