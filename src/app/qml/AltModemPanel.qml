// The ALT-Modem (Adaptive LDPC Transfer): the panel of a file modem with what belongs to
// this one alone.
import QtQuick
import QtQuick.Layouts
import StyxMTR

FileModemPanel {
    id: root
    prefix: "alt"
    readonly property var stages: modem.stages
    recommended: stages[modem.advice.stage] || ""
    missing: modem.advice.nextStage > 0
        ? qsTr("Für %1 fehlen %2 dB.").arg(stages[modem.advice.nextStage]).arg(Theme.num(modem.advice.missingDb, 1)) : ""
    signalMode: st.mode || ""
    applyHint: qsTr("Stellt den Mode wie empfohlen ein. Die Empfehlung lässt 2 dB Reserve und gilt für das S/N an Ihrer Station.")
    switchHint: qsTr("Schaltet auf den Datenbetrieb um, in dem das ALT-Modem sendet.")
    receiveHint: qsTr("Sucht im Empfangston nach Sendungen des ALT-Modems. USB einstellen, NR und Auto-Notch ausschalten. Während der eigenen Sendung pausiert der Empfang.")
    messageHint: qsTr("Sendet den Text als kleine Textdatei, im Mode aus „Senden mit“. Stop unter „Zum Senden“ bricht ab.")
    hint: qsTr("Experimentelle Funktion. ALT steht für Adaptive LDPC Transfer, ein eigenes Verfahren von StyXmtr. Die Gegenstation braucht ebenfalls StyXmtr. Signale und Nachfordern fehlender Segmente sind über QO-100 im Selbsttest geprüft, mit einer zweiten Station noch nicht.")
    choices: Component {
        ColumnLayout {
            spacing: 6
            FileModemChoice {
                objectName: "altStage"
                modem: root.modem
                key: "stage"
                label: "Mode"
                labelWidth: 44
                boxWidth: 100
                options: root.stages.map((name, i) => [i, name])
                hint: qsTr("Oben am sichersten, unten am schnellsten. Nötiges S/N: BPSK 1/2 −3 dB, QPSK 1/2 0 dB, QPSK 3/4 3 dB, 8PSK 2/3 6 dB, 16APSK 2/3 8 dB, 16APSK 3/4 10 dB. Beim Empfang erkennt StyXmtr den Mode selbst.")
            }
            FileModemChoice {
                objectName: "altReserve"
                modem: root.modem
                key: "reserve"
                label: "Reserve"
                labelWidth: 44
                boxWidth: 100
                options: [[0, "off"], [10, "10 %"], [20, "20 %"]]
                hint: qsTr("Hängt zusätzliche Blöcke an. Jeder ersetzt einen beliebigen Block, der unterwegs verloren ging. So kommt ein Bild oft ohne Nachfordern vollständig an. Dafür dauert die Sendung um diesen Anteil länger. Nachrichten und sehr kleine Dateien gehen ohne Reserve hinaus.")
            }
            FileModemChoice {
                objectName: "altSize"
                modem: root.modem
                labelWidth: 44
                boxWidth: 100
                key: "size"
                label: "Size"
                options: [320, 480, 640, 800, 854, 960, 1024, 1280].map(n => [n, n + " px"])
                hint: qsTr("Längere Seite des gesendeten Bildes. Kleinere Bilder bleiben, wie sie sind.")
            }
            FileModemChoice {
                objectName: "altQuality"
                modem: root.modem
                labelWidth: 44
                boxWidth: 100
                key: "quality"
                label: "Quality"
                options: [["low", "Low"], ["normal", "Normal"], ["high", "High"]]
                hint: qsTr("Wie stark das Bild komprimiert wird. High sieht besser aus und dauert länger.")
            }
        }
    }
}
