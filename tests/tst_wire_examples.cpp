// Every example message of the contract (contract/wire_examples.json) must be
// readable, unpackable and packable again byte for byte identically.
// The bytes were produced by LogRunner's pluto_wire - that is the benchmark.
#include <QFile>
#include <QtTest>

#include "wire/codec.h"
#include "wire/json.h"

using namespace styxmtr::wire;

namespace {

std::string fromHex(const std::string& hex) {
    return QByteArray::fromHex(QByteArray::fromStdString(hex)).toStdString();
}

std::string toHex(const std::string& raw) {
    return QByteArray::fromStdString(raw).toHex().toStdString();
}

// The same form as `_plain` in tools/contract_wire.py (AdalmPluto).
Value plain(const Value& value) {
    Value out = Value::map();
    switch (value.kind()) {
    case Value::Kind::Bytes:
        out.set("bytes", Value::string(toHex(value.asString())));
        return out;
    case Value::Kind::NdArray: {
        Value numbers = Value::list();
        const std::string& data = value.asString();
        if (value.dtype() == "<f4") {
            for (std::size_t i = 0; i + 4 <= data.size(); i += 4) {
                float f = 0;
                std::memcpy(&f, data.data() + i, 4);
                numbers.append(Value::number(static_cast<double>(f)));
            }
        }
        out.set("ndarray", numbers);
        out.set("dtype", Value::string(value.dtype()));
        Value shape = Value::list();
        for (auto dim : value.shape()) {
            shape.append(Value::integer(dim));
        }
        out.set("shape", shape);
        return out;
    }
    case Value::Kind::Tuple: {
        Value items = Value::list();
        for (const Value& item : value.items()) {
            items.append(plain(item));
        }
        out.set("tuple", items);
        return out;
    }
    case Value::Kind::List: {
        Value items = Value::list();
        for (const Value& item : value.items()) {
            items.append(plain(item));
        }
        return items;
    }
    case Value::Kind::Map:
    case Value::Kind::Record: {
        Value inner = Value::map();
        for (std::size_t i = 0; i < value.keys().size(); ++i) {
            inner.set(value.keys()[i], plain(value.items()[i]));
        }
        if (value.kind() == Value::Kind::Map) {
            return inner;
        }
        out.set("record", inner);
        return out;
    }
    case Value::Kind::Pairs: {
        Value pairs = Value::list();
        for (std::size_t i = 0; i + 1 < value.items().size(); i += 2) {
            pairs.append(Value::list({plain(value.items()[i]), plain(value.items()[i + 1])}));
        }
        out.set("pairs", pairs);
        return out;
    }
    default:
        return value;
    }
}

} // namespace

class TestWireExamples : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void jedes_beispiel_liest_sich_und_packt_sich_gleich_wieder() {
        QFile file(QStringLiteral(STYXMTR_CONTRACT_DIR "/wire_examples.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const Value all = parseJson(file.readAll().toStdString());
        QCOMPARE(all.get("format").asInt(), std::int64_t(1));
        int count = 0;
        for (const Value& example : all.get("examples").items()) {
            const QString name = QString::fromStdString(example.get("name").asString());
            const std::string raw = fromHex(example.get("hex").asString());
            const Message message = unpack(raw);

            // Header as in the contract (there with "blobs").
            Value expectedHeader = example.get("header");
            Value withBlobs = message.header;
            Value sizes = Value::list();
            for (const std::string& blob : message.blobs) {
                sizes.append(Value::integer(static_cast<std::int64_t>(blob.size())));
            }
            withBlobs.set("blobs", sizes);
            QVERIFY2(withBlobs == expectedHeader, qPrintable(name));

            // Unpack: the same meaning as in Python.
            Value decoded = Value::map();
            for (std::size_t i = 0; i < message.header.keys().size(); ++i) {
                decoded.set(message.header.keys()[i], plain(decode(message.header.items()[i], message.blobs)));
            }
            QVERIFY2(writeJson(decoded) == writeJson(example.get("decoded")),
                     qPrintable(name + ": " + QString::fromStdString(writeJson(decoded))));

            // Pack again: identical byte for byte.
            Blobs blobs;
            Value header = Value::map();
            for (std::size_t i = 0; i < message.header.keys().size(); ++i) {
                header.set(message.header.keys()[i], encode(decode(message.header.items()[i], message.blobs), blobs));
            }
            QVERIFY2(pack(header, blobs) == raw, qPrintable(name));
            ++count;
        }
        QVERIFY(count >= 37);
    }

    void stueckweise_ankommende_nachrichten() {
        Value header = Value::map();
        header.set("op", Value::string("ping"));
        header.set("id", Value::integer(7));
        const std::string one = pack(header, {});
        const std::string two = pack(header, {"abc", ""});
        const std::string stream = one + two;
        FrameReader reader;
        int got = 0;
        for (char c : stream) {
            reader.feed(&c, 1);
            while (auto message = reader.next()) {
                QCOMPARE(message->header.get("op").asString(), std::string("ping"));
                ++got;
            }
        }
        QCOMPARE(got, 2);
    }

    void zu_grosse_ankuendigung_wird_nicht_gelesen() {
        // 64 MiB are allowed, one byte more is not (like pluto_wire).
        std::string raw("\x04\x00\x00\x00\x00\x00\x00\x01", 8);
        FrameReader reader;
        reader.feed(raw.data(), raw.size());
        QVERIFY_THROWS_EXCEPTION(WireError, reader.next());
    }

    void falsche_blob_laengen_werden_abgelehnt() {
        Value header = Value::map();
        header.set("op", Value::string("x"));
        std::string raw = pack(header, {"abcd"});
        raw.pop_back();
        raw[7] = static_cast<char>(raw[7] - 1); // data length matches, blob list does not
        QVERIFY_THROWS_EXCEPTION(WireError, unpack(raw));
    }

    void kaputte_blob_angaben_werden_abgelehnt() {
        // The header comes before login. Previously an exception was thrown here
        // that nobody caught (std::invalid_argument, std::length_error), or
        // the length check overflowed.
        const auto frame = [](const std::string& head, const std::string& data) {
            std::string out;
            for (const std::size_t n : {head.size(), data.size()}) {
                out += static_cast<char>((n >> 24) & 0xFF);
                out += static_cast<char>((n >> 16) & 0xFF);
                out += static_cast<char>((n >> 8) & 0xFF);
                out += static_cast<char>(n & 0xFF);
            }
            return out + head + data;
        };
        const char* heads[] = {
            R"({"blobs":["x"]})",   R"({"blobs":[1,-1]})",  R"({"blobs":[1,18446744073709551615]})",
            R"({"blobs":[1e300]})", R"({"blobs":[NaN]})",   R"({"blobs":[1.0]})",
            R"({"blobs":"abc"})",   R"({"blobs":{"a":1}})",
        };
        for (const char* head : heads) {
            QVERIFY2(([&] {
                         try {
                             unpack(frame(head, "a"));
                         } catch (const WireError&) {
                             return true;
                         } catch (...) {
                         }
                         return false;
                     }()),
                     head);
        }
    }

    void zu_tiefes_json_wird_abgelehnt() {
        const std::string deep = std::string(kMaxJsonDepth + 1, '[') + std::string(kMaxJsonDepth + 1, ']');
        QVERIFY_THROWS_EXCEPTION(JsonError, parseJson(deep));
        const std::string ok = std::string(kMaxJsonDepth, '[') + std::string(kMaxJsonDepth, ']');
        QCOMPARE(parseJson(ok).kind(), Value::Kind::List);
        // Far beyond that the stack must not overflow.
        QVERIFY_THROWS_EXCEPTION(JsonError, parseJson(std::string(1'000'000, '[')));
    }

    void kommazahl_ausserhalb_von_int64_wird_abgelehnt() {
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, Value::number(1e300).asInt());
        QVERIFY_THROWS_EXCEPTION(std::invalid_argument, Value::number(std::nan("")).asInt());
        QCOMPARE(Value::number(-3.7).asInt(), std::int64_t(-3));
    }
};

QTEST_GUILESS_MAIN(TestWireExamples)
#include "tst_wire_examples.moc"
