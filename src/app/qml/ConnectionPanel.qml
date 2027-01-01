// The radio selector: which device StyXmtr works with, and what describes it.
// Lives in Settings > Radio. One radio is in use; the settings of the
// device further down the page belong to it. A change of the radio closes the
// connection, the next one waits for Connect.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import StyxMTR

ColumnLayout {
    id: panel
    objectName: "connectionPanel"
    required property var radio
    spacing: 6
    // The fields end where the left column of every HintRow ends (leftWidth).
    property real columnWidth: 380
    readonly property real labelWidth: 108
    readonly property real fieldWidth: columnWidth - labelWidth - 5
    readonly property var current: radio.activeRadio
    readonly property bool simulated: current.link === "synth"
    readonly property bool bridge: current.link === "bridge"
    readonly property bool usbReceiver: !!current.usb_receiver // RTL-SDR, Airspy: always a receiver
    readonly property bool web: !!current.web // a receiver on the Internet: always a receiver
    // The device is described while it is closed.
    readonly property bool editable: !radio.connected && !radio.busy && !radio.pttChecking
    // Another radio is in use now: the controls of the page show other values.
    signal radioSwitched()

    function nameOf(entry) { return entry.id === "synth" ? qsTr("Nachgebauter Transponder") : entry.name }
    // Text in a field that has not been taken over yet. On the Mac a click on a
    // button leaves the focus in the field.
    function commit() {
        for (const field of [nameField, lowField, highField, address, token, deviceUri])
            field.take()
    }
    function change(action) {
        commit()
        const before = current.id + current.prefix // another device has values of its own
        action()
        if (current.id + current.prefix !== before)
            radioSwitched()
    }

    // A text field that hands its value over with Enter or on leaving it and then
    // shows what is stored.
    component Entry: TextField {
        id: entry
        property string stored: ""
        property var apply: value => {}
        function take() {
            if (visible && enabled && acceptableInput && text !== stored)
                apply(text)
            text = Qt.binding(() => entry.stored)
        }
        Layout.preferredWidth: panel.fieldWidth
        text: stored
        onEditingFinished: take()
    }
    component Caption: Label {
        color: Theme.dim
        Layout.preferredWidth: panel.labelWidth
    }

    HintRow {
        objectName: "radioRow"
        leftWidth: panel.columnWidth
        hint: panel.simulated
              ? qsTr("Ohne Gerät: Baken und Ton zum Testen.")
              : qsTr("Frequenz, Betriebsart, Kalibrierung, Taktkorrektur, Höchstleistung, Konverter, Offsets, Bakenkorrektur und USB-Relais merkt sich StyXmtr je Radio. Ein Wechsel trennt die Verbindung. Ein neues Radio beginnt mit −20 dBm Höchstleistung, eine Kopie ohne Kalibrierung und Taktkorrektur. Löschen gilt sofort.")
        ComboBox {
            id: radioChoice
            objectName: "radioChoice"
            // Switches the radio; not a setting the window has to ask about.
            readonly property bool appliedByButton: true
            Layout.preferredWidth: panel.columnWidth
            enabled: !panel.radio.busy
            model: panel.radio.radios.map(entry => panel.nameOf(entry))
            // Not a binding: a new model sets the index to 0, and a longer list only
            // takes an index once it is there.
            function follow() { currentIndex = Math.max(0, panel.radio.radios.findIndex(entry => entry.id === panel.radio.activeRadio.id)) }
            onModelChanged: follow()
            Component.onCompleted: follow()
            Connections {
                target: panel.radio
                function onRadiosChanged() { radioChoice.follow() }
            }
            onActivated: index => {
                const id = panel.radio.radios[index].id
                panel.change(() => panel.radio.selectRadio(id))
                follow()
            }
        }
        RowLayout {
            spacing: 6
            Button {
                objectName: "radioNew"
                text: qsTr("Neu")
                enabled: !panel.radio.busy
                onClicked: panel.change(() => panel.radio.addRadio())
            }
            Button {
                objectName: "radioCopy"
                text: qsTr("Kopie")
                enabled: !panel.radio.busy && !panel.simulated
                onClicked: panel.change(() => panel.radio.copyRadio())
            }
            Button {
                objectName: "radioDelete"
                text: qsTr("Löschen")
                enabled: !panel.radio.busy && !panel.simulated
                onClicked: panel.change(() => panel.radio.removeRadio())
            }
        }
    }
    HintRow {
        objectName: "radioDetails"
        visible: !panel.simulated
        leftWidth: panel.columnWidth
        hint: panel.web
              ? qsTr("Ein Empfänger im Internet. StyXmtr spricht mit KiwiSDR, OpenWebRX und UberSDR und erkennt selbst, welcher es ist. Als Adresse genügt, was im Browser steht, zum Beispiel sdr.example.org:8073. Was er empfängt, sagt er beim Verbinden. Ton und Spektrum kommen fertig aus dem Internet, deshalb fehlen RADE, Memory-Receiver, IQ Record und die Bakenfunktionen. Bei OpenWebRX hören alle denselben Ausschnitt: Liegt Ihre Frequenz außerhalb, schaltet StyXmtr ihn für alle um. Viele Empfänger haben nur wenige Plätze, bitte nach dem Hören trennen.")
              : panel.current.prefix === "airspyhf:"
              ? qsTr("Ein Airspy HF+ Discovery empfängt nur. Adresse: airspyhf:0 ist der erste, oder airspyhf: mit der Seriennummer. Er reicht von 0,5 kHz bis 31 MHz und von 60 bis 260 MHz, dazwischen empfängt er nichts. Der Bereich gilt am Gerät, also hinter dem Konverter. StyXmtr braucht libairspyhf. Windows: airspyhf.dll mit den DLLs daneben in den Ordner StyXmtr/AIRSPY im Benutzerordner. Raspberry Pi: Paket libairspyhf1. Mac: brew install airspyhf. Antenne beim Senden mit einem anderen Gerät abziehen, zu viel Leistung zerstört den Eingang.")
              : panel.usbReceiver && panel.bridge
              ? qsTr("Adresse und Schlüssel der StyXmtr-Bridge, an deren Rechner der RTL-SDR-Stick steckt. Unter „Gerät“ steht der Stick: rtl:0 ist der erste, rtl:1 der zweite, oder rtl: mit der Seriennummer. Er empfängt nur. Der Tuner R820T/R828D reicht von 24 bis 1766 MHz, der Bereich gilt am Stick, also hinter dem Konverter. Die Bridge braucht librtlsdr (Raspberry Pi: Paket librtlsdr0, neuer librtlsdr2). Antenne des Sticks beim Senden mit einem anderen Gerät abziehen, zu viel Leistung zerstört den Eingang.")
              : panel.usbReceiver
              ? qsTr("Ein RTL-SDR-Stick (RTL2832) empfängt nur. Adresse: rtl:0 ist der erste Stick, rtl:1 der zweite, oder rtl: mit der Seriennummer. Der Tuner R820T/R828D reicht von 24 bis 1766 MHz, der Bereich gilt am Stick, also hinter dem Konverter. StyXmtr braucht librtlsdr. Windows: rtlsdr.dll und libusb-1.0.dll in den Ordner StyXmtr/RTL im Benutzerordner, dazu der Treiber WinUSB (Programm Zadig). Raspberry Pi: Paket librtlsdr2. Mac: brew install librtlsdr. Antenne des Sticks beim Senden mit einem anderen Gerät abziehen, zu viel Leistung zerstört den Eingang.")
              : (panel.bridge
               ? qsTr("Adresse und Schlüssel der StyXmtr-Bridge. Unter „Gerät“ steht die Adresse des Pluto, wie die Bridge ihn erreicht.")
               : qsTr("Am USB meldet sich der Pluto meist unter 192.168.2.1. Am Netzkabel vergibt der Router die Adresse."))
              + " " + qsTr("Der Frequenzbereich gilt am Gerät, also hinter dem Konverter, und engt nur ein. Ein AD9363 reicht ab Werk von 325 bis 3800 MHz. Ein Empfänger sendet nie.")
        warning: panel.editable ? "" : qsTr("Zum Ändern von Modell, Art, Bereich und Anschluss bitte trennen.")
        GridLayout {
            columns: 2
            columnSpacing: 5
            rowSpacing: 6
            Caption { text: qsTr("Bezeichnung") }
            Entry {
                id: nameField
                objectName: "radioName"
                placeholderText: panel.current.suggested
                stored: panel.current.name
                maximumLength: 60
                apply: value => panel.radio.updateRadio({ name: value })
            }
            Caption { text: qsTr("Modell") }
            ComboBox {
                objectName: "radioModel"
                enabled: panel.editable
                Layout.preferredWidth: panel.fieldWidth
                model: panel.radio.radioModels
                currentIndex: Math.max(0, model.indexOf(panel.current.model))
                // A stored Web-SDR is not on the list of a build without it.
                displayText: panel.current.model || currentText
                onActivated: index => panel.change(() => panel.radio.updateRadio({ model: model[index] }))
            }
            Caption { text: qsTr("Art") }
            ComboBox {
                objectName: "radioKind"
                Layout.preferredWidth: panel.fieldWidth
                enabled: panel.editable && !panel.usbReceiver && !panel.web
                model: [qsTr("Transmitter"), qsTr("Empfänger")]
                currentIndex: panel.current.receiver ? 1 : 0
                onActivated: index => panel.radio.updateRadio({ receiver: index === 1 })
            }
            Caption { visible: !panel.web; text: qsTr("Frequenzbereich") }
            RowLayout {
                visible: !panel.web // the receiver says it
                Layout.preferredWidth: panel.fieldWidth
                spacing: 6
                enabled: panel.editable
                Entry {
                    id: lowField
                    objectName: "radioLow"
                    Layout.preferredWidth: 80
                    horizontalAlignment: Text.AlignRight
                    stored: String(panel.current.low_mhz).replace(".", Theme.locale.decimalPoint)
                    validator: RegularExpressionValidator { regularExpression: /^\d{1,4}([.,]\d{1,4})?$/ }
                    apply: value => panel.radio.updateRadio({ low_mhz: Number(value.replace(",", ".")) })
                }
                Label { text: qsTr("bis"); color: Theme.dim }
                Entry {
                    id: highField
                    objectName: "radioHigh"
                    Layout.preferredWidth: 80
                    horizontalAlignment: Text.AlignRight
                    stored: String(panel.current.high_mhz).replace(".", Theme.locale.decimalPoint)
                    validator: RegularExpressionValidator { regularExpression: /^\d{1,4}([.,]\d{1,4})?$/ }
                    apply: value => panel.radio.updateRadio({ high_mhz: Number(value.replace(",", ".")) })
                }
                Label { text: "MHz"; color: Theme.dim }
                Item { Layout.fillWidth: true }
            }
            Caption { text: qsTr("Anschlussart") }
            ComboBox {
                objectName: "radioLink"
                Layout.preferredWidth: panel.fieldWidth
                // A receiver on USB has no network socket of its own.
                enabled: panel.editable && !panel.web && (!panel.usbReceiver || !!panel.current.bridge_possible)
                readonly property var keys: panel.web ? ["web"] : panel.usbReceiver ? ["usb", "bridge"] : ["usb", "ethernet", "bridge"]
                model: panel.web ? ["Internet"] : panel.usbReceiver ? ["USB", "StyXmtr-Bridge"] : ["USB", "Ethernet", "StyXmtr-Bridge"]
                currentIndex: Math.max(0, keys.indexOf(panel.current.link))
                onActivated: index => {
                    panel.commit()
                    panel.radio.updateRadio({ link: keys[index] })
                }
            }
            Caption { text: qsTr("Adresse") }
            Entry {
                id: address
                objectName: "address"
                enabled: panel.editable
                placeholderText: panel.bridge ? qsTr("plutopi.local oder 192.168.1.50:52100") : panel.web ? "sdr.example.org:8073" : panel.usbReceiver ? panel.current.prefix + "0" : "ip:192.168.2.1"
                stored: panel.current.address
                apply: value => panel.radio.updateRadio({ address: value })
            }
            Caption { text: panel.web ? qsTr("Kennwort") : qsTr("Schlüssel"); visible: panel.bridge || panel.web }
            Entry {
                id: token
                objectName: "token"
                visible: panel.bridge || panel.web
                enabled: panel.editable
                echoMode: TextInput.Password
                placeholderText: panel.web ? qsTr("meist leer") : qsTr("aus PlutoService/schluessel.txt auf dem Pi")
                stored: panel.current.token
                apply: value => panel.radio.updateRadio({ token: value })
            }
            Caption { text: qsTr("Gerät"); visible: panel.bridge }
            Entry {
                id: deviceUri
                objectName: "deviceUri"
                visible: panel.bridge
                enabled: panel.editable
                placeholderText: panel.usbReceiver ? panel.current.prefix + "0" : "ip:192.168.2.1"
                stored: panel.current.device
                apply: value => panel.radio.updateRadio({ device: value })
            }
        }
    }
    HintRow {
        objectName: "radioTransmit"
        visible: !panel.simulated && !panel.radio.receiveOnly
        leftWidth: panel.columnWidth
        hint: qsTr("Duplex: Sie hören sich beim Senden über den Satelliten selbst. Simplex: Beim Senden schweigt der Empfang, Wasserfall und S-Meter stehen still, auch die Memory-Receiver. Auf den direkten Bändern gilt immer Simplex. Das Gerät selbst läuft weiter in beiden Richtungen, eine Antennenumschaltung ersetzt Simplex also nicht. Selbsttest und TX-Abgleich brauchen Duplex.")
              + "\n\n" + qsTr("PTT-Ausgang: Mit „Firmware“ schaltet der Pluto seinen Ausgang selbst. „MIO0“ schaltet den Optokoppler des Pluto Plus über SSH. Dafür braucht der Rechner am Pluto den Schlüssel ~/.ssh/pluto_ecdsa, bei der StyXmtr-Bridge also der Pi. Kommt keine Verbindung zustande, sendet StyXmtr nicht. USB-Relais stehen unter IO-Steuerung und schalten zusätzlich.")
        warning: panel.radio.pttCheckPossible && !panel.radio.pttChecking ? panel.radio.pttCheckText : ""
        GridLayout {
            columns: 2
            columnSpacing: 5
            rowSpacing: 6
            Caption { text: qsTr("Betriebsart") }
            ComboBox {
                objectName: "radioDuplex"
                Layout.preferredWidth: panel.fieldWidth
                enabled: panel.editable
                model: ["Duplex", "Simplex"]
                currentIndex: panel.current.simplex ? 1 : 0
                onActivated: index => panel.radio.updateRadio({ simplex: index === 1 })
            }
            Caption { text: qsTr("PTT-Ausgang") }
            // Only the Pluto Plus has a choice. A GPO comes from the configuration file.
            ComboBox {
                objectName: "radioPttOutput"
                Layout.preferredWidth: panel.fieldWidth
                readonly property bool byGpo: panel.current.ptt_output === "gpo"
                readonly property bool byPin: String(panel.current.ptt_output).startsWith("mio")
                enabled: panel.editable && (panel.current.mio || byGpo || byPin)
                model: byGpo ? [qsTr("Firmware"), "MIO0 (Pluto Plus)", "GPO"] : [qsTr("Firmware"), "MIO0 (Pluto Plus)"]
                currentIndex: byGpo ? 2 : byPin ? 1 : 0
                onActivated: index => {
                    if (index < 2)
                        panel.radio.updateRadio({ ptt_output: index === 1 ? "mio" : "power" })
                }
            }
            Item { visible: panel.radio.pttCheckPossible; Layout.preferredWidth: panel.labelWidth }
            RowLayout {
                visible: panel.radio.pttCheckPossible
                spacing: 12
                Button {
                    objectName: "radioPttCheck"
                    text: qsTr("PTT prüfen")
                    enabled: panel.editable
                    onClicked: {
                        panel.commit()
                        panel.radio.checkPttOutput()
                    }
                    HoverHandler { id: checkHover }
                    ToolTip.visible: checkHover.hovered
                    ToolTip.delay: 600
                    ToolTip.text: qsTr("Zieht den PTT-Ausgang eine halbe Sekunde an, ohne HF. Eine angeschlossene Endstufe schaltet dabei auf Senden. Geht nur ohne Verbindung.")
                }
                Label {
                    objectName: "radioPttState"
                    color: panel.radio.pttCheckGood ? Theme.good : Theme.dim
                    font.pixelSize: 12
                    text: panel.radio.pttChecking ? qsTr("prüft") : panel.radio.pttCheckGood ? qsTr("in Ordnung") : ""
                }
            }
        }
    }
    // Connect on the left, address and state to its right. Like Connect/Disconnect
    // in the status bar: while connected the button reads "Trennen" and closes the
    // connection, otherwise it opens the radio in use. As wide as the wider
    // of the two words, so the state next to it does not move. 12 px above it
    // instead of the column's 6: the action stands apart from the fields.
    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: 6
        spacing: 12
        Button {
            id: connectButton
            objectName: "connectButton"
            text: panel.radio.connected ? qsTr("Trennen") : qsTr("Verbinden")
            highlighted: true
            implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                                    Math.ceil(Math.max(connectMetrics.advanceWidth, disconnectMetrics.advanceWidth)) + leftPadding + rightPadding)
            enabled: !panel.radio.busy && !panel.radio.pttChecking
            TextMetrics { id: connectMetrics; font: connectButton.font; text: qsTr("Verbinden") }
            TextMetrics { id: disconnectMetrics; font: connectButton.font; text: qsTr("Trennen") }
            onClicked: {
                panel.commit()
                if (panel.radio.connected)
                    panel.radio.close()
                else
                    panel.radio.open()
            }
        }
        Label {
            objectName: "connectionState"
            Layout.fillWidth: true
            elide: Text.ElideRight
            color: panel.radio.connected ? Theme.good : Theme.dim
            font.pixelSize: 12
            text: (panel.web ? panel.current.address : panel.radio.uri) + "  ·  " + (panel.radio.connected ? qsTr("offen") : panel.radio.busy ? qsTr("öffnet") : qsTr("zu"))
        }
    }
}
