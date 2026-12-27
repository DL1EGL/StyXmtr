// Digital SSTV (HamDRM): the panel of a file modem with what belongs to HamDRM alone.
import QtQuick
import QtQuick.Layouts
import StyxMTR

FileModemPanel {
    id: root
    prefix: "hamdrm"
    recommended: "%1, %2-QAM, RS%3".arg(modem.advice.mode).arg(modem.advice.qam).arg(modem.advice.rs)
    missing: modem.advice.nextQam > 0
        ? qsTr("Für %1-QAM fehlen %2 dB.").arg(modem.advice.nextQam).arg(Theme.num(modem.advice.missingDb, 1)) : ""
    signalMode: st.mode + (st.qam > 0 ? ", " + st.qam + "-QAM" : "")
    signalWidth: Theme.num(st.bandwidthKhz || 0, 1) + " kHz · "
    applyHint: qsTr("Stellt Mode, QAM und RS wie empfohlen ein. Die Empfehlung lässt 3 dB Reserve und gilt für das S/N an Ihrer Station.")
    switchHint: qsTr("Schaltet auf den Datenbetrieb um, in dem HamDRM sendet.")
    receiveHint: qsTr("Sucht im Empfangston nach digitalen SSTV-Bildern und Dateien. USB einstellen, NR und Auto-Notch ausschalten. Während der eigenen Sendung pausiert der Empfang.")
    messageHint: qsTr("Sendet den Text als kleine Textdatei, mit Mode, QAM und Width aus „Senden mit“. EasyPal zeigt ihn auch an. Stop unter „Zum Senden“ bricht ab.")
    hint: qsTr("Experimentelle Funktion. Senden und Mitlesen der eigenen Sendung sind über QO-100 geprüft. Der Empfang fremder Stationen und das Nachfordern fehlender Segmente sind über Funk noch nicht geprüft.")
    choices: Component {
        ColumnLayout {
            spacing: 6
            FileModemChoice {
                objectName: "hamdrmMode"
                modem: root.modem
                key: "mode"
                label: "Mode"
                options: [["A", "A"], ["B", "B"], ["E", "E"]]
                hint: qsTr("A ist am schnellsten, B hält Mehrwege besser aus, E am besten. Beim Empfang erkennt StyXmtr den Mode selbst.")
            }
            FileModemChoice {
                objectName: "hamdrmQam"
                modem: root.modem
                key: "qam"
                label: "QAM"
                options: [[4, "4"], [16, "16"], [64, "64"]]
                hint: qsTr("4 kommt am sichersten an und reicht ab knapp 6 dB S/N. 16 und 64 sind schneller, brauchen aber mehr: 16 ab 11 dB, 64 ab 16 dB.")
            }
            FileModemChoice {
                objectName: "hamdrmKhz"
                modem: root.modem
                key: "khz"
                label: "Width"
                options: [[2.3, Theme.num(2.3, 1) + " kHz"], [2.5, Theme.num(2.5, 1) + " kHz"]]
                hint: qsTr("Breite des Signals")
            }
            FileModemChoice {
                objectName: "hamdrmRs"
                modem: root.modem
                key: "rs"
                label: "RS"
                options: [[0, "off"], [1, "RS1"], [2, "RS2"], [3, "RS3"], [4, "RS4"]]
                hint: qsTr("Fehlerschutz über das ganze Bild: RS1 ersetzt bis zu 12 % verlorene Segmente, RS2 25 %, RS3 37 %, RS4 50 %. Dafür dauert die Sendung länger. Ohne RS wächst das Bild beim Empfänger mit. Kleine Bilder gehen immer ohne RS hinaus, EasyPal zeigt sie sonst oft nicht an.")
            }
            FileModemChoice {
                objectName: "hamdrmSize"
                modem: root.modem
                key: "size"
                label: "Size"
                options: [320, 480, 640, 800, 854, 960, 1024, 1280].map(n => [n, n + " px"])
                hint: qsTr("Längere Seite des gesendeten Bildes. Kleinere Bilder bleiben, wie sie sind.")
            }
            FileModemChoice {
                objectName: "hamdrmQuality"
                modem: root.modem
                key: "quality"
                label: "Quality"
                options: [["low", "Low"], ["normal", "Normal"], ["high", "High"]]
                hint: qsTr("Wie stark das Bild komprimiert wird. High sieht besser aus und dauert länger.")
            }
        }
    }
}
