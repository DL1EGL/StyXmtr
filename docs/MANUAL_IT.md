# StyXmtr – Manuale

*Versione 0.8.4b32 (beta), 2 gennaio 2027*

---

## 1. Di cosa si tratta

**StyXmtr** trasforma un ADALM-Pluto o un Pluto Plus in un
ricetrasmettitore. Riceve e trasmette tramite il satellite QO-100 e
direttamente su 2 m, 70 cm, 23 cm e 13 cm. Nella misura in cui il Suo Pluto
copre la gamma di frequenze, è possibile anche la ricezione da 70 MHz a
6 GHz.

Il programma funziona su Windows, sui Mac con chip Apple e sul Raspberry Pi.
Il Pluto può essere collegato allo stesso computer oppure a un Pi vicino alla
parabola, che StyXmtr raggiunge attraverso la rete. LogRunner, il logbook
dello stesso autore, può affiancarsi a StyXmtr e usare l'apparato insieme a
lui.

### Che cosa sa fare StyXmtr

* **Ricezione** in USB, LSB, CW, CW-R, AM, N-FM, nei modi dati USB-D, LSB-D, CW-D e
  CW-R-D, inoltre RADE V1 e V2 (voce digitale di FreeDV)
  e radiodiffusione FM (WFM, solo ascolto).
* **Grande cascata** con band plan, spot DX e indicatori delle memorie, più
  una vista di dettaglio attorno al VFO e dell'audio.
* **Correzione con il faro su QO-100**: il LNB deriva con la temperatura.
  StyXmtr misura il faro di continuo ed elimina lo scostamento, solo in
  ricezione. StyXmtr non sincronizza il segnale trasmesso.
* **Trasmissione** con compressore, clipper, larghezza di banda in
  trasmissione, roger beep, VOX con anti-VOX, equalizzatore del microfono,
  aiuto all'accordo e un voice-keyer con otto memorie.
* **Simplex sulle bande dirette**: mentre trasmette su di esse, il
  ricevitore è muto e la cascata si ferma.
* **VFO A e B**, split, RIT e XIT, tasti memoria, Auto-VFO e Auto-RIT.
* **Strumenti** per segnale, rapporto segnale/rumore, potenza in uscita e
  temperature, più uno storico dell'S-meter fino a un'ora.
* **Transcription** (sperimentale): StyXmtr scrive ciò che si dice su QO-100
  e, se lo desidera, lo traduce in tedesco o in inglese. Tutto viene calcolato
  sul suo computer.
* **CW Decoder** (sperimentale): StyXmtr scrive come testo il CW ricevuto, senza
  internet e senza un secondo programma.
* **HamDRM** (sperimentale): trasmettere e ricevere immagini digitali e piccoli file, come EasyPal e QSSTV.
  Le parti mancanti si possono richiedere di nuovo.
* **ALT-Modem** (sperimentale): scambiare immagini e piccoli file tra due StyXmtr, più in fretta che con HamDRM o con meno segnale.
* **Beacon multimediale** di AMSAT-DL: spot DX, bollettini e file.
* **Uscita per WSJT-X e FreeDV** nel protocollo di `rigctld` di Hamlib, con
  un proprio percorso audio per i modi dati.
* **Server TCI**: controllo e audio per WSJT-X in un'unica connessione, senza
  cavo virtuale. In più, dati I/Q per skimmer e programmi panoramici.
* **Condivisione con LogRunner**: i due programmi lavorano
  contemporaneamente sullo stesso Pluto.
* **Superfici di controllo**: Logitech MX Creative Console e qualsiasi
  controller MIDI, con apprendimento e modelli pronti. La console funziona
  anche senza Logi Options+, sul Raspberry Pi come su Windows e macOS.
* Interfaccia in sei lingue, tema chiaro e scuro.


## 2. Installazione

### 2.1 Windows

Avvii `StyXmtr-<versione>-win64-setup.exe`. Senza altre scelte installa solo
per il Suo account e non richiede diritti di amministratore. Se condivide il
computer con altri account, scelga «per tutti gli utenti» nella prima
finestra di dialogo.

StyXmtr porta con sé la libreria del Pluto, libiio. Per un Pluto in rete non
Le serve altro. Se il Pluto è collegato via USB e Windows non lo riconosce,
installi il driver USB di Analog Devices (PlutoSDR-M2k-USB-Drivers).

Il programma di installazione chiede all'inizio la sua lingua. Alla prima
installazione StyXmtr adotta questa lingua anche per la propria interfaccia.
Può cambiarla in qualsiasi momento in *Impostazioni > Aspetto*.

Un aggiornamento si installa allo stesso modo, e il programma di
installazione sostituisce la versione precedente. La lingua scelta in
StyXmtr resta invariata, purché nel programma di installazione scelga la
stessa lingua dell'ultima volta. Se ne sceglie un'altra, StyXmtr passa a
quella. Disinstallando, le Sue
impostazioni e registrazioni restano, perché non si trovano nella cartella
del programma.

### 2.2 Mac

Serve macOS 13.3 o successivo su un Mac con chip Apple (M1 o più recente).
libiio è contenuta nell'app, non occorre installare altro.

1. Decomprima `StyXmtr-<versione>-macos-arm64.zip` e trascini `StyXmtr.app`
   nella cartella *Applicazioni*.
2. Apple non ha autenticato StyXmtr. La prima volta faccia clic con il tasto
   destro sull'app, scelga *Apri* e confermi. Dopo si avvia normalmente.
3. macOS chiede l'accesso al microfono e alla rete locale. StyXmtr ha bisogno
   di entrambi: del microfono per trasmettere, della rete locale per
   raggiungere il Pluto e il Pi vicino alla parabola. Se ha rifiutato per
   errore, li riattivi in *Impostazioni di Sistema > Privacy e sicurezza*. Se
   la rete locale continua a non funzionare, disattivi lì StyXmtr, lo riattivi
   e lo riavvii.

Per trasmettere, colleghi il Mac alla rete via cavo se possibile. Via Wi-Fi il
flusso dati verso il Pluto ha facilmente dei vuoti, e si sentono nel segnale
trasmesso.

### 2.3 Raspberry Pi e PC Linux

Serve Raspberry Pi OS a 64 bit. Decomprima l'archivio e avvii lo script di
installazione:

```
tar xzf StyXmtr-<versione>-linux-arm64.tar.gz
bash StyXmtr/install.sh
```

Lo script scarica i pacchetti necessari (Qt 6 e libiio0), mette il programma
in `~/Programme/StyxMTR` e lo aggiunge al menu di avvio sotto *Hamradio*. Una
versione già presente viene messa da parte dallo script, non cancellata. Per
la Logitech MX Creative Console crea una regola udev, così StyXmtr può leggere
keypad e dialpad senza diritti di amministratore. Per questo chiede una volta
la password di sudo (paragrafo 9.5).

Su un PC Linux (x86_64) funziona allo stesso modo. L'archivio giusto dipende
dal Qt del sistema. Debian 13, LMDE 7, Ubuntu 26.04 e Linux Mint 23, che si basa
su di esso, hanno Qt 6.8 o più recente; lì prenda
`StyXmtr-<versione>-linux-x64.tar.gz`. Linux Mint 22 e Ubuntu 24.04 hanno solo
Qt 6.4. Per loro c'è `StyXmtr-<versione>-linux-x64-qt.tar.gz`. Porta con sé il
proprio Qt ed è quindi di circa 140 MB. Lo script scarica allora solo le
librerie di sistema di cui Qt ha bisogno. Se sceglie l'archivio sbagliato, lo
script le dice quale è quello giusto. Anche la ricerca di una nuova versione
resta sul tipo installato.

Dalla versione 0.8.1b10 StyXmtr disegna la sua finestra sul Pi senza il chip
grafico, solo con il processore. Sembra al contrario, ma è misurato: StyXmtr
dipinge comunque la cascata e lo spettro con il processore, e con il chip
grafico dovrebbe caricare ancora una volta ogni immagine finita. Senza il chip
grafico, a 0,768 MS/s StyXmtr usa circa mezzo core della CPU invece di quasi sei decimi,
con le stesse immagini al secondo. Se vuole comunque il chip grafico, avvii
StyXmtr con `QSG_RHI_BACKEND=opengl ~/Programme/StyxMTR/styxmtr`. Su Windows, macOS e PC Linux non
cambia nulla.

Se il Pi funziona senza schermo accanto al Pluto vicino alla parabola, basta
il servizio:

```
bash StyXmtr/install.sh --service-only
```

A quel punto `styxmtr-service` si avvia a ogni accensione e attende StyXmtr o
LogRunner sul PC sulla porta 52100. Lo script mostra alla fine la chiave per
il collegamento. Si trova anche in
`~/StyXmtr/PlutoService/schluessel.txt`.

Il servizio crea la chiave da solo al primo avvio, una sequenza casuale di 32
caratteri. Sul Pi quindi non c'è nulla da inserire. Le serve solo sul PC: in
StyXmtr in *Impostazioni > Radio > Pluto tramite StyXmtr-Bridge* (sezione
3.1), in LogRunner nelle sue impostazioni di collegamento. Entrambi la
ricordano, quindi la inserisce una sola volta. Se non l'ha più a portata di
mano, un comando sul Pi la mostra, anche da un PC via SSH:

```
cat ~/StyXmtr/PlutoService/schluessel.txt
```

La chiave resta la stessa finché non cancella il file. Allora il servizio ne
crea una nuova all'avvio successivo, e ogni PC deve inserirla di nuovo. Così
esclude per esempio un PC che non deve più avere accesso.

Se sul Pi gira già il servizio di LogRunner, lo script non ne installa un
secondo accanto, perché entrambi usano la stessa porta. Chiede se deve
disattivare il servizio di LogRunner. Del resto StyXmtr sul PC si collega
altrettanto bene al servizio di LogRunner.

#### StyXmtr-Bridge: il Raspberry Pi 5 come ponte verso il computer di stazione

Se l'ADALM-Pluto o uno dei suoi parenti è montato vicino alla parabola, di
solito è collegato al computer di stazione con un cavo Ethernet. Con la
StyXmtr-Bridge, StyXmtr permette anche di realizzare questo collegamento via
WLAN. Il Raspberry Pi 5 si occupa allora di tutta l'elaborazione del segnale e
invia al computer di stazione soltanto la cascata, lo spettro e l'audio. A
0,768 MS/s la quantità di dati scende così a circa un dodicesimo. StyXmtr sul
computer di stazione serve allora soltanto per la visualizzazione, i comandi e
l'ingresso e l'uscita audio.

Per usare la funzione sul PC scelga *Pluto tramite StyXmtr-Bridge* (sezione 3.1).
Poiché il Pluto e il Raspberry Pi 5 sono collegati direttamente con un cavo di
rete e nessun router distribuisce indirizzi, entrambi hanno bisogno di un
indirizzo IP fisso. Se la Sua WLAN usa lo stesso intervallo di indirizzi del
Pluto, per esempio entrambi in 192.168.1.x, la presa RJ45 del Pi deve essere
impostata in modo da comunicare soltanto con il Pluto. Con il NetworkManager
di Raspberry Pi OS si fa così, per un Pluto su 192.168.1.100 e il Pi su
192.168.1.10:

```
sudo nmcli con add type ethernet ifname eth0 con-name pluto-koffer \
  ipv4.method manual ipv4.addresses 192.168.1.10/32 \
  ipv4.routes "192.168.1.100/32" ipv4.never-default yes ipv6.method disabled
sudo nmcli con modify "Connessione cablata 1" connection.autoconnect no
sudo nmcli con modify <la Sua WLAN> 802-11-wireless.powersave 2
```

La seconda riga disattiva il profilo via cavo precedente, che aspetta un
router. In un Raspberry Pi OS in tedesco si chiama «Kabelgebundene Verbindung
1», in inglese «Wired connection 1». La terza riga disattiva il risparmio
energetico della WLAN, così il flusso di dati costante verso il PC non si
inceppa.

Ecco quanto passa sui collegamenti. Lo abbiamo misurato il 19 dicembre 2026
con un Pi 5, un Pluto a 0,768 MS/s e una WLAN nella banda dei 5 GHz con una
velocità di collegamento di 540 Mbit/s, per 30-60 secondi ogni volta:

| | Ricezione | Trasmissione |
|---|---|---|
| Cavo Pluto → Pi | 25,6 Mbit/s | 25,7 Mbit/s |
| Cavo Pi → Pluto | 25,3 Mbit/s | 25,3 Mbit/s |
| WLAN Pi → PC | 2,1 Mbit/s | 1,9 Mbit/s |
| WLAN PC → Pi | 0,13 Mbit/s | 0,4 Mbit/s |
| Pi, tutti e quattro i core della CPU insieme | 16 % | dal 15 al 21 % |
| StyXmtr sul PC Windows, tramite il Pi con la StyXmtr-Bridge | 16 % di un core della CPU | 17 % di un core della CPU |
| StyXmtr sul PC Windows, Pluto direttamente al PC | circa 38 % di un core della CPU | non misurato |

Sul cavo in trasmissione non cambia nulla. StyXmtr tiene sempre aperto il
flusso di trasmissione verso il Pluto, in ricezione è solo silenzioso. Nella
WLAN passa circa un dodicesimo dei dati grezzi, perché il Pi invia solo il
risultato finito. In trasmissione si aggiunge il Suo microfono nella direzione
opposta. Anche così il Pi è occupato al massimo per un quinto, e la WLAN usa
meno dell'uno per cento della sua velocità di collegamento. Se la WLAN si
indebolisce, per esempio perché il Pi sta in un contenitore chiuso vicino alla
parabola o lontano dal router, il margine resta ampio.

Il ponte alleggerisce chiaramente il PC. In un confronto diretto, con lo
stesso layout e il faro agganciato su un PC con Intel Core i5-13600K, StyXmtr
ha usato il 13 % di un core della CPU tramite il Pi e circa il 38 % con il
Pluto direttamente al PC. Al PC resta quindi circa un terzo, perché il faro,
QTOC e il faro multimediale li calcola allora il Pi. Su un PC veloce conta
poco, su un portatile o un mini PC di più.

Per i circa 2 Mbit/s basta il WLAN integrato del Pi 5. Una chiavetta WLAN USB
serve solo se la portata non basta, per esempio perché il Pi sta all'aperto
vicino alla parabola. In quel caso scegliete una chiavetta il cui driver sia
già nel kernel Linux. Noi abbiamo usato una TP-Link Archer T3U Plus (chip
RTL8812BU, driver `rtw88_8822bu`). Raspberry Pi OS la riconosce senza software
aggiuntivo. Le chiavette Realtek più recenti con Wi-Fi 6 o 7, invece, spesso
non funzionano ancora in modo affidabile su Linux, perché il loro driver USB è
ancora molto giovane.

Restate con il WLAN nella banda dei 5 GHz, se possibile. L'uplink di QO-100 si
trova a 2400 MHz, subito sotto il canale WLAN 1. Se il Pluto trasmette con un
amplificatore accanto al Pi, può saturare il ricevitore a 2,4 GHz della
chiavetta, e il collegamento cade proprio mentre trasmettete. Noi abbiamo
notato anche un'altra cosa: la chiavetta TP-Link funzionava benissimo a 5 GHz,
ma a 2,4 GHz perdeva la connessione dopo pochi secondi, perché lì riceveva
molto peggio. Una chiavetta con lo stesso chip di un altro produttore ha
tenuto a 2,4 GHz nello stesso punto. Provate quindi la vostra chiavetta sulla
banda che volete davvero usare, prima di portare il Pi alla parabola.

Il WLAN integrato si spegne con questa riga alla fine di
`/boot/firmware/config.txt`:

```
dtoverlay=disable-wifi
```

Dopo il riavvio la chiavetta si chiama `wlan0`. Un profilo WLAN creato prima
per la chiavetta come `wlan1` va spostato su questo nome. Controllate prima di
riuscire a raggiungere il Pi tramite la chiavetta. Altrimenti potrete
accedervi solo con schermo e tastiera, oppure tramite la scheda SD.

### 2.4 Nuova versione

All'avvio StyXmtr controlla su GitHub se esiste una versione più recente. Se
c'è, la barra di stato la mostra in verde in basso a destra, per esempio
*Nuova versione 0.7.1b1*. Un clic apre *Impostazioni > Informazioni*.

![Impostazioni, pagina Informazioni. Accanto al logo StyXmtr cerca una nuova versione.](images/it/settings_about.png)

Lì **Scarica** salva il file adatto al Suo computer nella cartella dei
download. Una barra mostra l'avanzamento, e **Annulla** lo interrompe. GitHub
indica una somma di controllo per ogni file, e StyXmtr la usa per verificare
il download. Se il file arriva danneggiato, StyXmtr lo scarta e Lei lo scarica
semplicemente di nuovo.

Su Windows **Installa** avvia il programma di installazione e StyXmtr si
chiude. Il programma di installazione sostituisce la vecchia versione come
nella sezione 2.1, e le Sue impostazioni restano.

Su Linux, cioè sul Pi e su un PC, **Installa** decomprime l'archivio e StyXmtr
si chiude. Poi `install.sh` installa la nuova versione senza chiedere nulla e
la avvia. Ci vogliono pochi secondi. Un servizio configurato continua a
funzionare come prima. Se la nuova versione ha bisogno di un pacchetto di
sistema che ancora manca, si apre un terminale con il solito `install.sh`, e lì
inserisce la password di sudo. La versione precedente resta come
`~/Programme/StyxMTR.alt-…`; quelle più vecchie le cancella `install.sh`. Cosa
è successo durante l'aggiornamento si trova in `~/.cache/styxmtr-update.log`.

Sul Mac **Mostra nella cartella** Le mostra il file. Poi lo installa come nella
sezione 2.2.

**Controlla ora** interroga GitHub subito. **Vedi su GitHub** apre la pagina
della nuova versione, dove trova che cosa è cambiato. Se non vuole che StyXmtr
vada in Internet all'avvio, tolga la spunta da *Cerca una nuova versione
all'avvio*. Senza Internet StyXmtr resta in silenzio. Solo *Informazioni*
indica allora che GitHub non era raggiungibile.


## 3. Il primo avvio

Al primo avvio StyXmtr funziona con un **transponder simulato**. Vede i fari
di QO-100 e un tono, e nulla di tutto ciò proviene da un apparato reale. Così
può provare tutto con calma.

### 3.1 Collegare il Pluto

I Suoi apparati si creano come **radio** in *Impostazioni > Radio*. Un
clic sul campo del collegamento, nella barra di stato, porta direttamente lì.
Si usa sempre una sola radio, quella scelta in alto nell'elenco.

Il **transponder simulato** c'è sempre. Non richiede apparati, serve per
provare e non si può né modificare né eliminare. Se usava già StyXmtr, trova il
Suo Pluto con tutti i suoi valori come radio pronta, e così anche una
StyXmtr-Bridge già configurata.

* **Nuovo** crea una radio. Parte con −20 dBm di potenza massima e senza
  calibrazione.
* **Copia** riprende tutto dalla radio scelta tranne calibrazione e correzione
  del clock, che valgono solo per un determinato apparato.
* **Elimina** toglie subito la radio scelta, senza chiedere.

Ogni radio ha:

* **Nome**: a piacere. Se il campo resta vuoto, StyXmtr usa modello e
  indirizzo.
* **Modello**: ADALM-Pluto, Pluto Plus, LibreSDR, RTL-SDR o Airspy HF+
  Discovery (vedi sotto).
* **Tipo**: trasmettitore o ricevitore. Con un ricevitore StyXmtr non trasmette
  mai, anche se l'apparato potrebbe. Allora sparisce tutto ciò che serve solo a
  trasmettere: il gruppo di trasmissione, gli strumenti TX, Split e XIT, le
  sezioni Audio, Transmit e Voice-Keyer, il cursore del microfono, le colonne di
  invio di HamDRM e ALT-Modem e, nelle impostazioni, per esempio la potenza
  massima, il pedale e il tasto CW. I tasti del controller MIDI e della console
  che trasmetterebbero non fanno nulla. Le assegnazioni e le colonne restano
  salvate e tornano con il prossimo trasmettitore.
* **Frequenze**: ciò che l'apparato deve ricevere, tra 70 e 6000 MHz. Valgono
  all'apparato, cioè dietro il convertitore: con un comune LNB, QO-100 arriva a
  circa 740 MHz. Non sbloccano altri segmenti di trasmissione.
  La scelta della banda mostra solo le bande comprese. Può trasmettere su 2 m,
  70 cm, 23 cm, 13 cm e QO-100. Le altre bande radioamatoriali, da 2200 m a
  6 cm, sono solo per la ricezione. Tra le bande compare *Band ---*.
* **Collegamento** e **Indirizzo**: su *USB* il Pluto si presenta come
  dispositivo di rete, di solito a `ip:192.168.2.1`. Con il cavo di rete
  (*Ethernet*) ha l'indirizzo che gli assegna il Suo router. Il prefisso «ip:»
  si può omettere. *StyXmtr-Bridge* è il Pi vicino alla parabola, con il suo
  indirizzo (`plutopi.local` o ad esempio `192.168.1.50:52100`) e la chiave da
  `~/StyXmtr/PlutoService/schluessel.txt` sul Pi. In *Dispositivo* c'è allora
  dove la Bridge trova il Pluto.
* **Modo**: *Duplex* o *Simplex*. In duplex, trasmettendo su QO-100 si sente
  attraverso il satellite. In simplex la ricezione tace durante la trasmissione,
  la cascata e l'S-meter si fermano, anche i ricevitori di memoria. È utile quando
  la Sua stazione non può ricevere mentre trasmette. L'apparato continua a
  lavorare in entrambe le direzioni, quindi il simplex non sostituisce una
  commutazione d'antenna. StyXmtr continua a seguire il beacon. L'autotest di
  HamDRM e ALT-Modem e la taratura TX richiedono il duplex.
* **Uscita PTT**: che cosa comanda l'amplificatore, vedi sotto.

StyXmtr ricorda inoltre per ogni radio: frequenza del VFO, modo, una larghezza
del filtro impostata a mano, correzione del clock, frequenza di campionamento,
potenza massima, potenza e potenza di Tune, buffer di trasmissione, modalità
2R2T e antenne, calibrazione, guadagno RF, HW AGC, convertitori, offset, correzione
con beacon, livello senza beacon e i relè USB. Tutto il resto vale per tutte le
radio.

Quando cambia radio, StyXmtr chiude il collegamento e attende *Connetti*. Il
VFO torna poi all'ultima frequenza usata con quella radio, nello stesso modo.
La prima volta, una radio nuova riprende la frequenza e il modo della
precedente. Se non può ricevere quella frequenza, il VFO parte dall'inizio del
suo intervallo. Durante la trasmissione il cambio è bloccato. Tipo, frequenze e
collegamento si modificano a collegamento chiuso.

*Connetti* apre l'apparato. A collegamento aperto il pulsante diventa
*Disconnetti* e lo chiude. Più rapido è **Connect**, a sinistra
nella barra di stato, che a collegamento aperto diventa **Disconnect**. StyXmtr
ricorda l'ultima radio usata e riparte da quella all'avvio successivo.

#### L'uscita PTT della radio

Con *Firmware* il Pluto commuta da solo la sua uscita PTT appena StyXmtr trasmette.
Così fa, ad esempio, il firmware PlutoDVB2. Il Pluto Plus offre in più *MIO0 (Pluto
Plus)*: StyXmtr commuta allora direttamente il fotoaccoppiatore dell'apparato.
Funziona solo via rete, con un collegamento cifrato (SSH) e una chiave al posto di
una password. Si prepara una volta sola:

1. Creare una chiave senza password: `ssh-keygen -t ecdsa -f pluto_ecdsa`. Entrambi
   i file vanno nella cartella `.ssh` della Sua cartella utente. Deve essere ECDSA,
   il Pluto non conosce Ed25519.
2. Accedere con `ssh root@` e l'indirizzo del Pluto e inserire lì il contenuto di
   `pluto_ecdsa.pub`: `mkdir -p /root/.ssh`, poi
   `echo 'contenuto del file' >> /root/.ssh/authorized_keys`.
3. Eseguire `device_persistent_keys` sul Pluto. Altrimenti la chiave sparisce al
   prossimo riavvio del Pluto.

Con la StyXmtr-Bridge la chiave va sul Pi, perché è il Pi a commutare.

*Prova PTT* attiva l'uscita per mezzo secondo, senza RF. Un amplificatore collegato
passa intanto in trasmissione. La prova funziona solo senza collegamento e non
attraverso la Bridge. Se StyXmtr non raggiunge l'uscita, non trasmette e ne indica il
motivo.

I relè USB commutano in aggiunta a questa impostazione. Si trovano in **Controllo IO**.

#### Una chiavetta RTL-SDR come ricevitore

Anche una chiavetta con RTL2832 può fare da radio. Creare una radio con
**Nuovo** e scegliere il modello **RTL-SDR**. La chiavetta può solo ricevere,
perciò il tipo è fisso. Come indirizzo, `rtl:0` è la prima chiavetta e `rtl:1`
la seconda. Se ne ha più d'una, usi piuttosto il numero di serie, per esempio
`rtl:00000001`. Così StyXmtr ritrova la stessa chiavetta anche in un'altra
presa.

StyXmtr parla con la chiavetta tramite la libreria librtlsdr, che non è inclusa:

* **Windows**: mettere `rtlsdr.dll` (64 bit) e `libusb-1.0.dll` nella cartella
  `StyXmtr\RTL` della cartella utente. La chiavetta richiede anche il driver
  WinUSB, che il programma Zadig installa.
* **Raspberry Pi e Linux**: il pacchetto `librtlsdr2`, sui sistemi più vecchi
  `librtlsdr0`.
* **Mac**: `brew install librtlsdr`.

La chiavetta può stare anche al computer della StyXmtr-Bridge, per esempio al
Raspberry Pi. Scelga allora *StyXmtr-Bridge* come **Collegamento**. Indirizzo e
chiave sono quelli della Bridge, e in *Dispositivo* sta la chiavetta, per
esempio `rtl:0`. In questo caso la libreria librtlsdr va sul computer della
Bridge. Se lì è collegato anche un Pluto, crei per lui una radio propria e cambi
con la selezione.

Ecco che cosa cambia rispetto al Pluto:

* Le frequenze vanno da 24 a 1766 MHz. Fin lì arrivano i tuner R820T e R828D,
  altre chiavette coprono meno. QO-100 funziona con un comune LNB.
* Le frequenze di campionamento sono 0,768, 1,344 e 2,304 MS/s. In una prova, di
  più non arrivava per intero.
* StyXmtr scrive la correzione del clock a ogni connessione, perché la chiavetta
  la dimentica. Le chiavette semplici sbagliano spesso di qualche decina di ppm.
* Il guadagno RF si muove negli scatti del tuner.
* In Windows la chiavetta resta occupata dopo *Disconnetti* finché non chiude
  StyXmtr. Solo allora può usarla un altro programma.
* Senza beacon l'S-meter è solo orientativo. Il suo riferimento viene dal Pluto.
  Lo regoli con un segnale noto in **Livello senza faro**.

Se sceglie il modello RTL-SDR per un Pluto esistente, StyXmtr ne conserva
indirizzo e valori e li ripristina appena rimette il modello di prima. Il tipo
resta allora su ricevitore finché non lo cambia.

**Attenzione:** stacchi l'antenna della chiavetta quando trasmette nelle vicinanze
con un altro apparato. Troppa potenza ne distrugge l'ingresso.

#### Un Airspy HF+ Discovery come ricevitore

Per le onde corte e più in basso va bene un Airspy HF+ Discovery. Crei una radio
con **Nuovo** e scelga il modello **Airspy HF+ Discovery**. Anche questo può solo
ricevere e sta sempre su USB. L'indirizzo `airspyhf:0` indica il primo. Se ne ha
più di uno, usi il numero di serie.

StyXmtr gli parla con la libreria libairspyhf, che non è inclusa:

* **Windows**: metta `airspyhf.dll` (64 bit) e le DLL che la accompagnano
  (`libusb-1.0.dll` e `pthreadVC2.dll`) nella cartella `StyXmtr\AIRSPY` della
  Sua cartella utente.
* **Raspberry Pi e Linux**: il pacchetto `libairspyhf1`.
* **Mac**: `brew install airspyhf`.

Che cosa cambia rispetto al Pluto:

* Riceve da 0,5 kHz a 31 MHz e da 60 a 260 MHz. In mezzo e più in alto non
  riceve nulla, nemmeno QO-100 con un comune LNB.
  Se gira il VFO in questo intervallo, salta dall'altra parte. StyXmtr rifiuta una
  frequenza digitata al suo interno.
* La frequenza di campionamento è sempre 0,768 MS/s.
* È tarato in fabbrica. La Sua correzione del clock si aggiunge al valore di
  fabbrica, StyXmtr non cambia nulla in modo permanente nell'apparato.
* Il guadagno RF va a passi di 6 dB, il più alto accende il preamplificatore.
* Fino a 30 MHz, S9 è −73 dBm. Il riferimento viene dal Pluto e qui è solo
  orientativo. Lo regoli con un segnale noto in **Livello senza faro**.

Stacchi anche la sua antenna quando trasmette nelle vicinanze.

### 3.2 La configurazione

Se LogRunner ha già una configurazione del Pluto
(`~/LogRunner/plutotrx/AdalmPluto.json`), StyXmtr ne legge i valori: LNB,
frequenza di campionamento, guadagno, potenza di trasmissione e così via.
StyXmtr non scrive mai in questo file. Un file proprio si indica con
`--config <file.json>`.

StyXmtr salva le Sue impostazioni in un file nella Sua cartella utente:
`~/StyXmtr/StyXmtr.ini`, su Windows `C:\Users\<nome>\StyXmtr\StyXmtr.ini`. Lì
si trovano frequenza, modo, preset dell'equalizzatore, l'ultimo collegamento
e tutto il resto che imposta in StyXmtr. Può farne una copia di sicurezza,
copiarlo su un altro computer o cancellarlo per ripartire da zero, con
StyXmtr chiuso. A ogni avvio StyXmtr crea accanto una copia `StyXmtr.ini.bak`. Se si perdono impostazioni, chiuda StyXmtr e rinomini la copia in `StyXmtr.ini`. Se all'avvio il file ha meno della metà delle voci della copia, la vecchia copia resta com'è. StyXmtr non usa il registro. *Impostazioni > Informazioni* mostra dove si trova tutto.

### 3.3 Abilitare la trasmissione

La trasmissione è abilitata di fabbrica. Se vuole bloccarla, per esempio per
una dimostrazione, avvii StyXmtr con `--no-tx`:

```
styxmtr --no-tx
```

La potenza massima con cui StyXmtr trasmette si imposta con *Potenza massima* in
*Impostazioni > Radio* (capitolo 10). Se il Pluto è collegato, StyXmtr
si ricollega brevemente dopo una modifica, mai nel mezzo di una trasmissione. Su
QO-100 vale questa regola: il Suo segnale deve arrivare più debole del faro.
Cominci basso e salga a poco a poco.


## 4. La finestra principale in breve

A sinistra c'è la grande cascata, con l'indicazione di frequenza sotto. Più
in basso si aprono le sezioni che Le servono al momento, come *Dettaglio* o
*Audio*. A destra c'è la barra laterale con strumenti, banda e modo, VFO,
volume e PTT. In fondo c'è la barra di stato.

![La finestra principale su QO-100 con il tema chiaro. Il faro è agganciato, la scala è in S.](images/it/main_qo100.png)

### 4.1 La barra laterale

![La barra laterale con strumenti, banda, VFO, volume e PTT.](images/it/sidebar.png)

Il pulsante **<** in alto a destra, sopra il bandscope, chiude la barra laterale. La cascata occupa allora tutta la larghezza della finestra e il pulsante mostra **>**. Un clic su di esso riporta la barra laterale. StyXmtr ricorda se è aperta. Senza la barra laterale manca anche il pulsante PTT; potete comunque trasmettere con il tasto ^ e con le altre vie di PTT. Finché la barra laterale è chiusa, StyXmtr mostra gli strumenti in alto a destra nello spettro: il gruppo RX in ricezione, il gruppo TX in trasmissione, senza il gruppo Stato. Le barre seguono lo stile degli indicatori che avete scelto (paragrafo 4.2).

In cima ci sono gli **Strumenti** (paragrafo 4.2). Sotto ci sono quattro
elenchi per banda, modo, filtro e NR. Non hanno titolo: ogni valore dice a che
cosa serve, *Band 13cm/3cm*, *Mode USB*, *Filter FIL 2*, *NR Off*. Se il
vostro Pluto ha due ingressi e due uscite (firmware `2r2t`), sopra Band c'è
*ANT RX1/RX2* e sopra Mode *ANT TX1/TX2* (paragrafi 5.5 e 7.2). Entrambi compaiono solo con la **modalità 2R2T** attiva in *Impostazioni > Radio*. Sotto
ci sono **Auto notch** e **HW AGC** e poi lo **Squelch** (paragrafo 5.7). Segue un campo per la
frequenza con l'unità accanto (Hz, kHz o MHz): digiti la frequenza e prema
Invio. Può separare le migliaia con spazi, come nella grande indicazione, per
esempio `10 489 750` in kHz, oppure con punti. Un'unità scritta alla fine (`145,5 MHz`,
`145500k`) vale prima della lista. Punti e virgole non servono: se l'unità scelta non dà una frequenza
che StyXmtr riceve, il campo prende quella adatta. `144` diventa 144 MHz,
`144300` diventa 144,300 MHz, `10489750` diventa 10489,750 MHz. Poi vengono i pulsanti del VFO con RIT, XIT, Auto-VFO e Auto-RIT
(capitolo 6), quindi i tasti **AF-Set 1** e **AF-Set 2** (i set AF), sotto il **Volume**, con la scritta *AF*, e **MIC**, e in fondo AF Mute e Mic Mute.

Un set AF è una coppia di altoparlante e microfono, per esempio la cuffia,
oppure il microfono da tavolo con gli altoparlanti del PC. Quali dispositivi
appartengono a quale set lo sceglie in *Impostazioni > Audio* (capitolo 10). Un
clic sul tasto commuta subito, e il tasto del set attivo è evidenziato.
Passandoci sopra col mouse, indica i suoi dispositivi. Con il set cambiano anche
il volume e tutto ciò che sta nella sezione Audio (paragrafo 7.3). **MIC** è il
guadagno del microfono della sezione Audio, qui ancora una volta a portata di
mano.

Quali modi offre l'elenco **Modo** lo stabilisce in
*Impostazioni > Aspetto* (capitolo 10).

Quattro pulsanti commutano rapidamente. **AF Mute** spegne l'audio di
ricezione; in USB-D, LSB-D, CW-D e CW-R-D è bloccato, perché lì il programma
riceve sempre la ricezione. **Mic Mute** silenzia il microfono: StyXmtr trasmette allora
silenzio, e il VOX non commuta. **VOX** e **Roger beep** attivano e
disattivano queste due funzioni. Con il VOX non c'è roger beep. **Roger beep**
attiva il tipo scelto per ultimo nella sezione Audio: il tono Quindar o la CW ID.
Il pulsante porta il nome di quel tipo: **Roger beep** con il tono Quindar,
**CW ID** con la CW ID.

Sopra, sotto il titolo Transmit, **PWR** imposta la potenza di trasmissione,
sulla stessa scala della potenza TX-Tune (paragrafo 7.1). Accanto si legge
subito quanti dBm ne risultano. Che cosa significa 100 % lo stabilisce la
potenza massima in *Impostazioni > Radio* (capitolo 10). Con PWR tutto a
destra si legge lì la potenza massima in dBm. Se cambia la potenza massima
durante una trasmissione, StyXmtr si ricollega appena la trasmissione è finita.

Il grande pulsante **PTT** commuta tra ricezione e trasmissione e diventa
rosso mentre trasmette. Sotto si trovano i pulsanti delle sezioni, in due
gruppi uno sotto l'altro, ciascuno in ordine alfabetico. La **fila di
pannelli 1** raccoglie le visualizzazioni Beacon sync, Detail, MM beacon e
S-Plot, la **fila di pannelli 2** tutto ciò che va da Audio a Voice-Keyer. Un
clic apre una sezione, un secondo clic la chiude. In Def#2 e Def#3 le due file
stanno invece come barre sopra le sezioni (paragrafo 4.5).

Tutti i pulsanti e i valori degli elenchi della finestra principale sono
uguali in ogni lingua, in inglese. Un amico che usa StyXmtr in francese vede
gli stessi pulsanti. Titoli, scritte, suggerimenti e la finestra
*Impostazioni* seguono la lingua scelta. La tabella del paragrafo 4.4 dice
quale pulsante apre quale sezione.

Se la finestra diventa stretta, la grande frequenza si sposta sopra i
comandi della cascata. Così tutto entra anche in uno schermo largo 1280
pixel, se chiude la colonna Memory sul bordo sinistro. Aperta, StyXmtr
richiede poco meno di 1600 pixel.

### 4.2 Strumenti

Gli strumenti formano tre gruppi. **RX** per la ricezione: AF, Livello, S e
S/N. **TX** per la trasmissione: ALC, MIC, PO e PTT. **Stato** per il Pluto:
Faro, FPGA e RF. Il titolo **Strumenti** sta sopra il bandscope grande,
all'altezza della prima fila di marcatori di memoria.

**S** mostra l'intensità del segnale. Su QO-100 StyXmtr la tara sul faro: il
faro vale S9, misurato come la sua potenza distribuita in modo uniforme sui
suoi 800 Hz. Così S9 resta stabile anche quando la traccia del faro pulsa al
ritmo dei suoi dati. Un segnale SSB forte quanto il faro segna circa S9, una
portante della stessa potenza molto di più. Se impostate l'unità su dBm o
dBµV, StyXmtr pone il faro uguale a −93 dBm. Questi valori sono una scala
legata al faro, non un livello misurato all'ingresso. Su 2 m, 70 cm, 23 cm e
13 cm vale S9 = −93 dBm secondo la IARU Regione 1, inteso come portante non
modulata all'ingresso. Lì StyXmtr stima il livello dal guadagno RF, vedi il capitolo 10. **S/N** è il rapporto segnale/rumore nel filtro. A rigore è (S+N)/N, segnale e rumore insieme rispetto al solo rumore, quindi un punto libero mostra circa 0 dB. L'indicazione fa la media su 0,3 s e non scende mai sotto 0,0 dB, perché un valore più basso sarebbe solo l'oscillazione del rumore. Dopo la calibrazione il riferimento di rumore segue il guadagno RF, perciò potete cambiarlo anche dopo. Conta anche la larghezza del filtro (FIL 0 a FIL 3), perché StyXmtr riporta il riferimento di rumore alla banda di rumore del filtro scelto. Un segnale stretto come un faro o una portante CW mostra quindi più S/N con un filtro stretto, proprio come si sente anche più chiaro. Confrontate perciò solo valori misurati con lo stesso filtro. Durante la
trasmissione, **PO** mostra la potenza di picco all'uscita del Pluto in dBm e **ALC** la regolazione che protegge
il trasmettitore dalla sovramodulazione. PO resta 6 dB sotto la potenza impostata: con 0 dBm e Tune con sinusoide, PO mostra −6 dBm. Non è un errore. La potenza impostata vale per campioni di trasmissione a fondo scala (0 dBFS), ma StyXmtr li porta solo fino a −6 dBFS e tiene questo margine contro la sovramodulazione. PO calcola la potenza dall'impostazione e dal picco dei campioni di trasmissione, quindi mostra ciò che il Pluto eroga davvero. Anche un misuratore di potenza all'uscita dovrebbe indicare circa 6 dB in meno. **RF** e **FPGA** sono temperature
all'interno del Pluto in °C. Se d'estate si scalda vicino alla parabola, lo
vede prima qui.

**PTT** mostra quanto tempo resta fino al timer PTT (sezione 10). In ricezione
la barra è piena, in trasmissione si accorcia verso sinistra. Verde significa
che resta almeno la metà, giallo meno della metà, rosso l'ultimo 5 per cento.
Se il timer PTT è su 0, la barra non compare.

**MIC** mostra il livello del microfono o dell'audio di trasmissione, **AF**
l'audio di ricezione sulla scheda audio. Per entrambi vale 0 dB = −18 dBFS.
dBFS significa «decibel sotto il fondo scala»: 0 dBFS è il valore più alto
che il sistema può rappresentare, e tutto ciò che sta sotto è negativo.
**Livello** mostra il livello di ricezione nel filtro di canale, prima che
intervenga la regolazione. **Faro** indica con un punto colorato se la
correzione con il faro funziona.

In Impostazioni > Aspetto scegliete come appaiono gli strumenti.
**Strumenti** ha due caselle da spuntare da sole o insieme. Di fabbrica sono
entrambe vuote e tutti i gruppi restano senza titolo. *Nomi dei gruppi* mette
RX, TX e Stato sopra come titoli a sinistra. Con *Cambio gruppo RX/TX* vedete
solo RX in ricezione e solo TX in trasmissione; Stato resta sempre. Lo spazio è
alto quanto il maggiore dei due gruppi, così sotto non salta niente. Con
entrambe le caselle spuntate, il gruppo visibile mantiene il suo nome.
**Indicatori di livello** vale per tutte le barre, compreso il VU meter in
Audio. *Segmenti* divide tutte le barre allo stesso modo, in caselle strette di 4 px. *Continua* mostra le zone di colore senza divisione come sfondo, e un solo tratto segue il livello. *Barra* ha lo stesso sfondo, ma lo riempie in chiaro da 0 fino al livello, senza buchi. **Inerzia degli indicatori** calma le barre. *Nessuna* mostra subito
ogni lettura; è l'impostazione di fabbrica. *Media* sale subito e scende in
circa 300 ms, più o meno come un VU meter. *Forte* sale in circa 100 ms e
scende in circa 1,5 s. Il segno di picco segue sempre il valore reale. PTT, RF
e FPGA non hanno inerzia.

### 4.3 La barra di stato

All'estremità sinistra c'è la radio in uso. Un clic su di essa apre la pagina
*Radio* delle impostazioni. Se il nome è troppo lungo, il mouse lo mostra per
intero. Accanto ci sono due pulsanti. **Connect** apre il collegamento impostato
in *Radio*. Una volta aperto, il pulsante
diventa **Disconnect** e lo chiude; una trasmissione in corso termina.
Accanto, **Settings** apre le impostazioni.

Segue il collegamento con un punto: verde significa
aperto, giallo «in apertura», grigio chiuso. Un clic su di esso apre
*Radio*. Seguono frequenza e modo. Mentre trasmette, lì compare un
**On Air** rosso.

Poi viene il flusso dati: la frequenza di campionamento, i blocchi persi e le
interruzioni dell'audio. Se questi numeri salgono, qualcosa si inceppa tra il
Pluto e il computer. Seguono lo stato del faro e i messaggi di errore. Se
StyXmtr rifiuta di trasmettere, lì compare anche il motivo, per esempio che la
frequenza cade su un faro. All'estremità destra compaiono *Nuova versione*,
se c'è, e **Exit** a schermo intero.

### 4.4 Le sezioni

| Sezione | Pulsante | Contenuto | Paragrafo |
|---|---|---|---|
| Audio | Audio | microfono, equalizzatore, VOX, muto RX, roger beep, CW ID | 7.3 |
| Bandscope | Bandscope | risoluzione, velocità, funzione finestra, colori, zoom, picchi | 5.3 |
| Beacon MM | MM beacon | beacon multimediale | 8.3 |
| CW Decoder | CW Decoder | scrivere come testo il CW ricevuto | 5.9 |
| Dettaglio | Detail | spettro e cascata attorno al VFO e dell'audio | 5.4 |
| FreeDV | FreeDV | RADE V1 e V2 | 7.6 |
| HamDRM | HamDRM | trasmettere e ricevere immagini digitali e piccoli file | 7.8 |
| ALT-Modem | ALT-Modem | scambiare immagini e piccoli file più in fretta o con meno segnale, solo tra StyXmtr | 7.9 |
| Memory | Memory | tasti memoria | 6.4 |
| Recording | Recording | registrare la ricezione, trasmettere registrazioni, registrare e riprodurre I/Q | 7.7 |
| Ricezione | Receive | HW AGC, guadagno RF, filtro, NR, notch, deviazione FM | 5.5 |
| S-Plot | S-Plot | andamento dell'intensità del segnale | 5.6 |
| Sinc. faro | Beacon sync | faro centrale, scostamento, stato | 8.1 |
| Trasmissione | Transmit | potenza, compressore, larghezza di banda | 7.2 |
| Trascrizione | Transcription | trascrivere e tradurre la ricezione | 5.8 |
| Tune | Tune | aiuto all'accordo | 7.1 |
| Voice-Keyer | Voice-Keyer | otto memorie vocali | 7.5 |

Sinc. faro, Dettaglio, Beacon MM e Grafico S-meter formano la **fila di
pannelli 1**, tutte le altre la **fila di pannelli 2**. Sinc. faro e Beacon MM
compaiono solo mentre StyXmtr lavora su QO-100,
FreeDV solo con la libreria RADE. StyXmtr ricorda quali sezioni erano aperte.

### 4.5 Due forme di base

In *Impostazioni > Aspetto* sceglie come sono disposte le sezioni sotto la
cascata. Def#1 ha una forma di base, Def#2 e Def#3 l'altra. Un layout proprio prende la forma di base del layout da cui l'ha salvato.

In **Def#1** tutte le sezioni stanno una sotto l'altra e scorre l'intera
finestra. Ogni pulsante sotto PTT accende e spegne la sua
sezione da solo, quante ne vuole insieme.

Def#2 è quello predefinito in una nuova installazione. **Def#2** e **Def#3**
dividono l'area sotto la cascata in due parti:

* **In alto la fila di pannelli 1, le visualizzazioni:** Sinc. faro, Dettaglio, Beacon MM e Grafico S-meter. Di fabbrica se ne vede una sola alla volta. Un clic su un altro pulsante cambia visualizzazione, un secondo clic sullo stesso la chiude. Tutte e quattro hanno allora la stessa altezza, così nulla salta quando cambia. Senza la spunta in **Fila di pannelli 1: Un solo pannello alla volta**, più visualizzazioni stanno una sotto l’altra, ognuna alta quanto serve al suo contenuto.
* **Sotto la fila di pannelli 2, i comandi:** ALT-Modem, Audio, Bandscope, CW Decoder, Ricezione, FreeDV, HamDRM, Memory, Recording,
  Trasmissione, Transcription, Tune, User-Btn e Voice-Keyer, quanti ne vuole insieme (o uno solo, vedi
  **Un solo pannello alla volta** nel capitolo 10). Questa parte
  riempie il resto della finestra e scorre da sola. La sua barra di pulsanti
  resta ferma. Ogni sezione è alta solo quanto serve al suo contenuto.

In Def#2 e Def#3 i pulsanti non stanno sotto PTT, ma come barra subito sopra la
loro parte. Così cascata e
visualizzazione restano ferme mentre scorre i comandi.

Se la finestra è troppo bassa, cresce da sola. Quando aprite in alto una
visualizzazione, StyXmtr allunga la finestra verso il basso finché ci stanno
la visualizzazione, la barra dei pulsanti della fila di pannelli 2 e una parte
dei comandi sotto. Quando aprite in basso un'area, la finestra diventa alta
abbastanza da mostrarla per intero. Non supera mai l'altezza dello schermo e
non si rimpicciolisce quando chiudete qualcosa. Ingrandita o a schermo intero
la dimensione resta com'è.


## 5. Ricevere

### 5.1 La grande cascata

La curva in alto mostra lo spettro, e sotto scorre la cascata.

Un clic sintonizza quella frequenza, e la linea rossa indica la frequenza di
ricezione. La rotella del mouse sposta il VFO di un passo. Funziona anche con
Magic Mouse e trackpad: uno scatto, un passo.

Può anche **trascinare** la linea rossa. Sopra di essa il puntatore diventa una
doppia freccia orizzontale. Tenga premuto il tasto sinistro del mouse: la linea
segue il puntatore finché non lo rilascia, e anche l'audio la segue. La frequenza
si aggancia al passo di sintonia, cioè alla cifra sottolineata del grande
indicatore di frequenza. Senza zoom ogni pixel copre qualche centinaio di hertz.
Per gli ultimi hertz ingrandisca con lo zoom o usi la rotella del mouse.

In modalità CENT la linea non si può trascinare, perché lì l'immagine si sposta
con il VFO. Resta ferma anche in trasmissione e in RADE. Se una trasmissione
inizia durante il trascinamento, il VFO resta dove si trova in quel momento.

Sopra la cascata, una striscia mostra gli spot DX del beacon multimediale e i
Suoi tasti memoria occupati, ciascuno sopra la sua frequenza. Da ogni
etichetta scende una linea tratteggiata verticale nella cascata, anche dal
segno *FreeDV* (sezione 7.6). Quante righe ha
questa striscia si imposta in *Impostazioni > Aspetto*.

Sotto la cascata, una striscia colorata mostra il **band plan**: su QO-100
quello del transponder a banda stretta, su 2 m, 70 cm, 23 cm e 13 cm il band
plan del DARC per la Regione 1 IARU. Mostra dove si trovano CW, SSB, digitali,
fari, FM, ponti ripetitori e satelliti.

**Mode Follow Bandplan**, in *Impostazioni > Aspetto*, imposta il modo secondo il band plan.
Di fabbrica è spento. Se lo spunta, StyXmtr cambia modo appena il VFO si ferma in un
altro segmento:

| Segmento | Modo |
|---|---|
| CW e fari | CW |
| Digitale su QO-100, MGM sui 2 m | USB-D |
| SSB | USB |
| FM e ripetitori, inoltre DIGI sui 2 m (packet radio e APRS) | N-FM |
| MIX, SAT, ATV, DATV, LINK/DV, su QO-100 il faro centrale e quello superiore | resta com'è |

Se poi sceglie a mano un altro modo, vale fino al segmento successivo. Resta anche ciò
che va già bene, per esempio CW-R nel segmento CW o RADE V2 in quello digitale. I tasti
di memoria, i ricevitori di memoria e le etichette di frequenza portano il proprio modo,
che ha la precedenza. Lo stesso vale per WSJT-X e altri programmi che sintonizzano via
rigctld o TCI in un modo dati. Mentre trasmette non cambia nulla. Sulle bande senza la
striscia del band plan, come le onde corte, la spunta non ha effetto.

Sopra la cascata ci sono anche etichette verdi, le etichette di frequenza.
All'inizio sono cinque su QO-100: **WSJT-X** su 10489,540 MHz, **FreeDV** su
10489,640 MHz, **HamDRM** su 10489,630 MHz, **BC** per Broadcast su
10489,855 MHz ed **EM** per Emergency, cioè le emergenze, su 10489,860 MHz.
Passandoci sopra con il mouse, StyXmtr mostra la frequenza e la descrizione. Un
clic sintonizza lì e imposta anche modo, filtro e NR. All'inizio WSJT-X e HamDRM
passano in USB-D, FreeDV in RADE V2, BC ed EM in USB con FIL 1 e NR OM-LSA. In *Impostazioni > Etichette freq.* sceglie quali etichette
vedere e aggiunge le sue (sezione 10).

Con il faro agganciato, StyXmtr non trasmette in nessun punto tra 10489,745 e
10489,755 MHz. Quel tratto appartiene al faro centrale. Se sintonizzate lì e
premete il PTT, StyXmtr rifiuta e indica il motivo nella barra di stato. Prima
dell'aggancio è bloccato solo il faro stesso.

La cascata resta scura anche nel tema chiaro. Su sfondo chiaro i segnali
deboli scompaiono.

### 5.2 Porzione e colori

Sotto la cascata si imposta che cosa mostra. In **modo FIX** mostra una
porzione fissa, che si sceglie con *Edge 1* fino a *Edge 7*. Su una banda
diretta, FIX mostra l'intera finestra che il Pluto sta campionando. In
**modo CENT** la porzione segue il VFO. La sua larghezza si sceglie in
*Span*, da ±2,5 kHz a ±1 MHz. Viene offerto solo ciò che la
**frequenza di campionamento** consente: fino a ±250 kHz a 0,768 MS/s,
±500 kHz a 1,344 MS/s, ±750 kHz a 2,304 MS/s e ±1 MHz a 3,072 MS/s. Se abbassa
la frequenza, StyXmtr prende la porzione più larga che ci sta ancora e torna
alla sua scelta con la frequenza più alta.

In modo FIX può anche **ingrandire** nell'elenco *Modo*: da *FIX x2* a
*FIX x16* attivano FIX con quel livello di zoom, *FIX (fixed edges)* da solo vale
1x. Vengono offerti solo i livelli che lasciano una vista di almeno 5 kHz. Il Bandscope mostra allora solo una parte della porzione
fissa, a *4x* un quarto. In basso nel Bandscope, subito sopra il piano di
banda, compare una barra orizzontale. Il suo cursore indica quale parte sta
guardando. Lo trascini, clicchi accanto o giri la rotella del mouse sopra la
barra, e la vista si sposta. Un doppio clic sulla barra riporta la vista sul
VFO. Finché trascina il cursore, StyXmtr calcola l'immagine in modo grossolano
(*coarse*), così segue più in fretta. Quando lo lascia, torna a valere la sua
risoluzione. A un nuovo livello di
zoom la cascata ricomincia da capo.

In CENT e con lo zoom il Bandscope mostra anche il filtro di ricezione, come la
vista di dettaglio: un'area chiara con due bordi rossi tratteggiati. In FIX 1x
resta solo la linea del VFO, perché il filtro sarebbe largo pochi pixel.

![Zoom 8x su QO-100. La barra in basso nel Bandscope mostra dove si trova la vista. Il VFO è fuori a destra, e la freccia al bordo lo indica.](images/it/main_zoom.png)

La rotella del mouse sopra il Bandscope continua a sintonizzare il VFO. Il VFO
può uscire dalla vista, e la vista non lo segue. Una freccia al bordo sinistro
o destro indica allora da quale parte si trova il VFO. Per sintonizzarsi su una
frequenza della vista, ci clicchi sopra come al solito.

Con i tasti del VFO *VFO A*, *VFO B*, *A = B*, *B = A* e *A ⇄ B* è diverso:
saltano su un'altra frequenza. Se questa cade fuori dalla vista, la vista salta
insieme e mette il VFO al centro, per quanto lo permettono i bordi. Se cade
dentro la vista, la vista resta dov'è. I tasti memoria *M1*, *M2* e così via
fanno lo stesso, anche quando li richiama via MIDI o rigctld.

Con lo zoom anche la risoluzione diventa più fine. StyXmtr ricalcola lo spettro
per la vista, e a *16x* i punti di frequenza sono sedici volte più fitti. Così
separa segnali che senza zoom si fondono in un'unica riga. Poiché ogni punto
copre meno banda, raccoglie anche meno rumore, circa 12 dB in meno a *16x*.
StyXmtr lo compensa: il rumore resta alla sua altezza quando si ingrandisce, e
la scala S si sposta di conseguenza. Un segnale conserva il suo valore S e si
stacca più nettamente dal rumore. Il *Livello rif.* mantiene la sua
impostazione.

**Livello rif.** e **Ampiezza** comandano i colori. Il livello di riferimento
stabilisce da dove l'immagine si schiarisce, l'ampiezza quanti dB copre la
scala dei colori. Funziona come luminosità e contrasto di un monitor.

La **linea S9** dello spettro si può afferrare con il mouse. Sopra di essa il
puntatore diventa una doppia freccia verticale. Trascinando la linea verso
l'alto, la visualizzazione si espande: il bordo inferiore con il rumore resta
dov'è e la zona tra il rumore e S9 guadagna altezza. Trascinata verso il basso,
si comprime di nuovo. StyXmtr imposta livello rif. e ampiezza in modo che S9
stia sotto il puntatore, e i due cursori seguono. Tenendo premuto Maiusc si
sposta solo la scala; l'ampiezza resta. Un doppio clic sulla linea riporta
entrambi a 0 dB e 60 dB. Un clic sulla linea non sintonizza. Quando uno dei
cursori arriva a fine corsa, la linea si ferma. Il livello rif. va da −20 a
+40 dB, verso l'alto quanto in Dettaglio: dall'impostazione iniziale S9 si porta così fino al bordo
superiore. La linea esiste solo con
l'unità S, dBm o dBµV e un riferimento per S9 (vedere *Unit* in 5.3). Con dBm
e dBµV è la linea gialla a −93 dBm o 14 dBµV. L'ampiezza si regola a passi
di 1 dB.

### 5.3 Sezione Bandscope

![La sezione Bandscope.](images/it/rig_scope.png)

Ogni elenco mette il suo nome davanti al valore, per esempio *Resolution coarse*. Gli elenchi stanno in tre gruppi. Sotto **Bandscope** c'è ciò che vale per spettro e cascata insieme (*Window* e *Colors*). Sotto **Cascata** ci sono *Speed* e *Levels*. **Spettro** ha tre colonne: *Resolution* e *Smoothing*, accanto *Peak*, *Peak label* e *Unit*, e a destra *Max hold* con la sua casella sotto.

**Resolution** (risoluzione) va da *coarse* a *very fine*. Più fine separa meglio i
segnali vicini, ma richiede più calcolo. **Speed** imposta la velocità della
cascata (*fast*, *medium*, *slow*).

**Levels** stabilisce come la cascata distribuisce i colori. Con *Auto* li trova da sola: il rumore resta nella parte bassa e scura della scala dei colori e conserva le sue sfumature fini, i segnali diventano chiari. Con *Ref/Range* usa livello di riferimento e ampiezza come lo spettro, come fa SDR#. Quei due cursori regolano allora anche la cascata. *Levels* vale allo stesso modo per le cascate di *Detail*, attorno al VFO e dell'audio. Con *Ref/Range* seguono lì i cursori di livello di riferimento e ampiezza della vista Detail.

**Window** sceglie la funzione finestra per il calcolo dello spettro: Hann,
Blackman-Harris, Youssef-Touil o Kaiser-Bessel. Le immagini come lenti
diverse. Una mostra i segnali più nitidi, un'altra fa debordare meno i
segnali forti sui vicini. Hann va bene quasi sempre.

**Colors** sceglie lo schema di colori per tutte le visualizzazioni insieme:
Bandscope, Dettaglio, BF, beacon MM e S-Plot. *StyXmtr Def#1*, *StyXmtr Def#2* e *StyXmtr Def#3* vanno dal blu notte al
turchese e al giallo, fin quasi al bianco, con la curva gialla. Si distinguono
solo per l'area sotto la curva dello spettro: Def#1 disegna solo la linea, Def#2
la riempie in modo uniforme, Def#3 con una sfumatura. Di fabbrica è impostato
Def#1. *Spectravue* viene dal programma SDR omonimo e va dal nero al blu, al turchese e al verde, fino al giallo, al rosso e al rosa; anche qui le curve sono arancioni. Il cambio ricolora anche ciò che è già
nella cascata.

In più StyXmtr porta con sé dieci schemi di colore come file: le palette per il
waterfall che Alexandru Csete ha raccolto per SatNOGS (Black-white, Blue-white,
Current, Glow, Linrad, Nature, RGB1, RGB2 e SDR#) e *WebSDR*, con i colori delle pagine WebSDR, dal nero al blu, al viola e all'arancione, fino al giallo e al bianco. Al primo avvio StyXmtr li crea nella cartella degli schemi
propri. Lì li modifica, rinomina o cancella come i suoi. Ciò che cancella non
ritorna. Se uno dei suoi schemi ha già lo stesso nome, il suo resta intatto.

Ogni schema di colori stabilisce anche come StyXmtr disegna l'area sotto la
curva dello spettro. Per uno schema proprio lo sceglie in *Impostazioni > Schemi
di colori* alla voce **Area** e lo salva con *Salva*, come i colori. *Sfumatura*
disegna nel colore della curva, intensa al livello del rumore, pallida verso il
bordo inferiore. Così disegnano anche StyXmtr Def#3 e Spectravue. *Uniforme* riempie
l'area ovunque con la stessa intensità. *Solo linea* toglie l'area e disegna
solo la curva. Vale per il bandscope e per la vista di dettaglio. Se vuole uno
schema integrato con un'altra area, crei una copia con *Nuovo*. Nel file dello
schema la scelta compare come `"fill"` con `gradient`, `solid` o `line`. Se il
campo manca, come in uno schema di SDR++, vale la sfumatura.

**Peak** segna i 3, 5 o 7 segnali più forti. In **Peak label** sceglie
che cosa mostrano i segni: un simbolo, il livello o la frequenza. **Unit**
imposta la scala in S, dBm o dBµV. Su QO-100 funziona solo con il faro
agganciato, perché è lui a fornire il riferimento per S9. Su 2 m, 70 cm, 23 cm
e 13 cm vale S9 = −93 dBm, e lì l'unità si può sempre scegliere.

**Max hold** (mantenimento picchi) funziona come sull'IC-7300: per ogni frequenza lo
spettro tiene il livello più alto come una sottile linea bianca sopra la
curva. Così vede anche un segnale che compare solo per un attimo. Può
scegliere *Off*, *3 s*, *10 s*, *30 s* o *Permanent*. Finito il tempo di
mantenimento, in quel punto la linea salta al livello attuale; con
*Permanent* resta. Se sceglie di nuovo il valore, la linea riparte da capo.
Succede lo stesso quando cambia la porzione, *Livello rif.* o
*Ampiezza*.

Sotto si trova la casella **Mantenimento livellato**. Senza la spunta, Max hold
tiene i picchi delle immagini non livellate. Così resta visibile anche un
segnale breve che il livellamento toglierebbe dalla curva, e la linea sta
spesso ben sopra la curva. Con la spunta, Max hold usa il livellamento di
*Smoothing* e la linea resta vicina alla curva. Di fabbrica la
casella è vuota; senza Max hold è disattivata.

**Smoothing** smussa la curva dello spettro in quattro livelli: *Off*, *low*,
*medium* e *high*. Mescola ogni immagine con le precedenti: il fondo di rumore
si calma, e un segnale nuovo compare comunque subito. Agisce solo sulla curva,
non sulla cascata, ma su ogni spettro, anche quello della vista Dettaglio.
Nel bandscope grande ogni livello agisce allo stesso modo a ogni frequenza di
campionamento. Fornisce sempre lo stesso numero di immagini al secondo; a
1,344 MS/s ogni immagine media più FFT. Per questo anche la cascata scorre
alla stessa velocità a ogni frequenza.
L'altezza della cascata si regola in *Impostazioni > Aspetto*.

### 5.4 Sezione Dettaglio

La vista di dettaglio ha due metà, una specie di lente d'ingrandimento. A
sinistra vede i dintorni del VFO, qualche kHz per lato. A destra vede l'audio
di ricezione stesso, cioè ciò che esce dall'altoparlante. Ogni metà mostra
spettro e cascata, e quella destra può mostrare anche la forma d'onda. Sotto
sceglie che cosa vedere (*All*, *Spectrum*, *Waterfall*, *Spectrogram*, *Waveform*),
oltre a span, livello di riferimento e ampiezza. Un clic nella metà sinistra
sintonizza il VFO in quel punto. Può anche trascinare la linea rossa del VFO al
centro, come nella cascata grande (5.1) e con lo stesso passo di sintonia.
L'immagine resta ferma e la linea la attraversa insieme al filtro. Nel frattempo
un bordo può restare vuoto. Quando rilascia, il VFO torna al centro.

Come nella cascata grande, una linea rossa a sinistra segna la frequenza di
ricezione. Due linee rosse tratteggiate segnano inizio e fine del filtro scelto
(FIL 0 a FIL 3), e la zona tra di esse è leggermente schiarita. La cascata
grande mostra solo la linea del VFO.

Se la metà destra è su *Spectrum*, una linea tratteggiata del colore delle linee verticali del bandscope segna
1 kHz. Così stimate l'altezza del tono a colpo d'occhio, per esempio quando vi
sintonizzate su un radiofaro. Le altre viste non mostrano la linea.

Se riducete lo span, la visualizzazione diventa più fine. StyXmtr calcola
allora solo la parte visibile e la campiona più fitta, fino a quattro volte più
fine del solito (circa 3 Hz invece di 11,7 Hz per punto). Così separate due
toni distanti solo pochi hertz. In cambio l'immagine reagisce un po' più
lentamente; al livello più fine una riga copre circa 0,3 s. Un tono inoltre sta
più in alto sul rumore, perché il rumore si distribuisce su più punti.

In WFM la metà sinistra mostra l'intera emittente broadcast, fino a ±100 kHz
attorno al VFO. La destra arriva a 20 kHz, così vede anche il tono pilota a
19 kHz. StyXmtr tiene valori di span propri per la WFM, gli altri modi
mantengono i loro.

La metà destra offre in più *Spectrogram*. Mostra allora l'audio di ricezione
come spettrogramma: la frequenza in verticale, 0 Hz in basso e lo span in
alto. Il tempo scorre in orizzontale; la colonna più recente è a sinistra e si
sposta verso destra. A sinistra legge la frequenza, in basso i secondi. Un
fischio continuo appare come una linea orizzontale.

Anche *Waveform* scorre da sinistra a destra: la parte più recente è a
sinistra e l'asse sotto conta all'indietro da 0 in millisecondi.

### 5.5 Sezione Ricezione

![La sezione Ricezione.](images/it/rig_rx.png)

**HW AGC** è il controllo automatico del guadagno dentro il Pluto. Sceglie *HW AGC Off*,
*HW AGC Slow* o *HW AGC Fast*. Anche **Filtro** e **NR** portano il loro nome nel valore. Se è spento, vale il **Guadagno RF** fisso da 0 a 70 dB.

**DSP AGC** è il secondo controllo. Lavora nel computer, dietro il filtro, e mantiene l'audio allo
stesso volume. L'elenco sta sotto il guadagno RF e sotto di esso c'è il cursore **Guadagno DSP**. Con
*DSP AGC Auto* StyXmtr regola il guadagno da sé e il cursore mostra quello in uso. Se
sceglie *DSP AGC Off*, vale il guadagno fisso che Lei imposta con il cursore, da -20
a 60 dB. StyXmtr parte dall'ultimo valore del controllo, quindi l'audio non fa salti. Con Off i
segnali forti restano forti e quelli deboli restano deboli. Se arriva molto più livello, StyXmtr
limita l'audio, che suona distorto. In quel caso abbassi il guadagno. In FM, WFM, RADE e RADE V2 non
c'è nulla da scegliere e l'elenco è grigio. I ricevitori Memory regolano sempre il livello da sé.
StyXmtr ricorda l'impostazione per ogni radio.

**Filtro** sceglie una di quattro larghezze di filtro per modo (FIL 0 fino a
FIL 3). Con **Larghezza filtro** adatta il filtro scelto: in SSB e CW da 100
a 3500 Hz, in AM e FM da 2 a 20 kHz.

**NR** attiva la riduzione del rumore. Il metodo si chiama OM-LSA. Impara
come suona il rumore costante e lo toglie, un po' come il Suo orecchio dopo
un po' non sente più il ronzio di un ventilatore. **NR livello** stabilisce
quanto energicamente agisce. In RADE e nei modi dati resta spenta, perché lì
falserebbe il segnale.

**ANT RX** sta nella barra laterale sopra Band e compare solo se il vostro
Pluto offre due ingressi di ricezione. Per
questo il suo firmware deve essere in modalità `2r2t` (`fw_setenv mode 2r2t`,
poi riavviare); un Pluto Plus spesso arriva già così. Scegliete *ANT RX1* o
*ANT RX2*. StyXmtr ricorda la scelta per ogni banda. Con l'LNB su RX1 e
l'antenna dei 2 m su RX2, la ricezione passa da sola all'altro ingresso quando
cambiate banda. In rete viaggia sempre un solo ingresso, quindi la quantità di
dati resta la stessa. Ogni commutazione perde circa 20 ms di ricezione. Il
trasmettitore si sceglie a parte, con ANT TX accanto (paragrafo 7.2). ANT RX compare solo con la modalità 2R2T attiva (*Impostazioni > Radio*, capitolo 10).

**Auto notch** (nella barra laterale) cerca i fischi, per esempio una portante in mezzo a una
conversazione, e li elimina da sé.

**Deviazione FM** vale per ricezione e trasmissione in N-FM. Scelga
*±2,5 kHz* per la canalizzazione a 12,5 kHz prevista dal band plan del DARC,
oppure *±5 kHz* per gli apparati con canalizzazione a 25 kHz. Se una stazione
suona distorta o molto bassa, spesso la deviazione non corrisponde.

### 5.6 Sezione S-Plot

Il grafico mostra l'intensità del segnale degli ultimi 1, 5, 15 o 60 minuti, un
valore al secondo. Così vede, per esempio, se una stazione si sta lentamente
indebolendo. L'unità si sceglie come per la cascata (S, dBm, dBµV), e in più ci sono
*S/N* e *Beacon S/N*. A destra ci sono il valore attuale e il massimo, la media e il
minimo del periodo. Per S, dBm e dBµV il grafico ha bisogno del faro agganciato
come riferimento. Curva e area appaiono come lo spettro del Bandscope, nello
schema di colori scelto lì in *Colors*.

**S/N** mostra lo storico del S/N che trova anche tra gli strumenti
(sezione 4.2): di quanto il segnale al VFO supera il rumore, in dB. Non serve un
faro agganciato.

Sotto l'unità c'è **Smussa**. Se lo spunta, la curva si calma, perché ogni
punto mostra allora la media degli ultimi secondi. Quanti dipende dal periodo:
5 s con 1 min, 10 s con 5 min, 30 s con 15 min e 60 s con 60 min. Il bordo
destro resta il presente. I valori a destra del grafico non vengono smussati, lì
vede sempre i picchi e i cali reali.

**Beacon S/N** aiuta a puntare la parabola. L'intensità del segnale non serve a
questo, perché il faro è il riferimento per S9: con il VFO sopra, il grafico
mostra sempre circa S9. Con *Beacon S/N* vede invece, in dB, di quanto il faro
supera il rumore accanto. Dentro c'è il rumore di LNB e transponder, e non
serve alcuna calibrazione. Non serve nemmeno che il faro sia agganciato. Basta
che StyXmtr l'abbia trovato; fino ad allora compare un trattino. Il titolo
indica il faro misurato. Di fabbrica è quello centrale.

Ruoti la parabola a piccoli passi e aspetti circa un secondo dopo ciascuno,
perché un nuovo valore arriva con questo ritmo. Conta solo se la curva sale o
scende. Il numero in sé è più alto del S/N degli strumenti
(sezione 4.2), perché
StyXmtr misura una fetta molto stretta intorno al faro. I valori di fari
diversi non si possono confrontare. StyXmtr registra tutte le
unità insieme. Se cambia unità, lo storico compare subito.

### 5.7 Volume e squelch

**Volume** (nella barra laterale *AF*) va da 0 a 200 %. In USB-D, LSB-D, CW-D e CW-R-D il regolatore si ferma a 100 %, perché oltre il limitatore mescolerebbe tra loro i segnali dati. RADE e RADE2 arrivano a 200 %, dato che lì il limitatore riceve solo la voce già decodificata. Lo **Squelch** tiene muto l'altoparlante finché
arriva solo rumore. A sinistra c'è la lista e alla sua destra la **soglia**:

* **SQL-Off**: lo squelch è disattivato, si sente tutto.
* **SQL-Level**: si apre appena il segnale supera la soglia.
* **SQL-Level&Voice**: si apre solo quando il segnale supera la soglia e qualcuno
  parla.
  Una portante o il rumore restano muti.

Quando lo squelch è attivo, la lista è evidenziata a colori. La soglia va da 0
a 100 % e stabilisce quanto deve essere chiaro il segnale. Agisce con SQL-Level e
con SQL-Level&Voice. Con SQL-Level&Voice, 0 % significa che decide solo il riconoscimento della voce.

### 5.8 Sezione Transcription

Transcription scrive ciò che viene detto e lo mostra in una finestra propria. Se
lo desidera, sotto ogni riga compare la traduzione in tedesco o in inglese. Così
può seguire un QSO in francese o in spagnolo senza conoscere la lingua.

**Nota:** Transcription è sperimentale. Il testo può essere sbagliato,
soprattutto con segnali deboli e con i nominativi. La traduzione la fa una
macchina, e a volte sbaglia il senso. Metta anche in conto che comportamento e
comandi cambino nelle prossime versioni.

La funzione è pensata per QO-100. C'è in entrambi i layout, ma non sul
Raspberry Pi. Lì la potenza di calcolo non basta: anche il modello piccolo
stenta a stare al passo e il Pi si rallenta per il calore. Sul Pi la sezione
mostra quindi solo un avviso. In alto la sezione
ha il tasto e tre scelte:

* **Transcription** avvia il riconoscimento e apre la finestra. Un secondo clic
  spegne entrambi, come pure la chiusura della finestra.
* **Modello**: *Turbo* riconosce meglio, anche i dialetti. *Small* è più
  piccolo e calcola più in fretta, ma sbaglia di più. Di fabbrica c'è Turbo.
* **Lingua**: lasci qui *Auto*. Così StyXmtr riconosce a ogni passaggio quale
  lingua si parla. Se fissa una lingua e ne arriva un'altra, il modello la
  traduce di nascosto, e male.
* **Traduci**: *Off*, *German* o *English*. Se il testo è già nella lingua di
  destinazione, la traduzione non c'è.

Sotto seguono il tasto **Save text** e la casella **Own TX** (vedi sotto). Con Save text acceso, StyXmtr scrive subito ogni riga
in un file di testo nella cartella delle registrazioni. Si chiama come una
registrazione, ma finisce in `.txt`, per esempio
`20261213_092600UTC_10489850kHz.txt`. Accanto la sezione dice che cosa
succede: *Caricamento del modello …*, poi per esempio
*in corso · 0,65 × tempo reale · Lingua: German*. Il numero dice quanto tempo
serve a StyXmtr per un secondo di suono. Se supera 1 o la riga dice
*non sta al passo*, scelga Small.

![La finestra Trascrizione. Sotto ogni riga c'è la traduzione, i nominativi sono in grassetto.](images/it/transcription.png)

**La finestra** mostra una riga per passaggio: ora in UTC, frequenza in kHz, la
lingua riconosciuta e il testo. La riga più recente sta in basso. I nominativi
sono in grassetto, anche se compitati: «Delta Lima One Echo Golf Lima» diventa
DL1EGL. Lo stesso per i locator: «Juliet Oscar 31 India Echo» diventa JO31IE. La traduzione sta nella riga sotto, un po' più chiara. Se cambia la
frequenza di più di 1 kHz, una linea con la nuova frequenza separa le righe.
**Copy** copia tutto come testo negli appunti, **Clear** svuota la finestra.

Di fabbrica StyXmtr non trascrive la sua emissione. Finché il PTT è premuto,
il riconoscimento si ferma. Su QO-100 però lei si sente tornare dal satellite.
Spunti **Own TX** e StyXmtr trascrive anche il suo passaggio, così come torna
dal satellite. Queste righe portano *TX* davanti alla lingua, per esempio
*TX IT*. Così vede quanto bene la si capisce. Sulle altre bande durante la
trasmissione non torna nulla, lì il tasto non ha effetto.

**Scaricare i modelli.** I modelli sono troppo grandi per l'installatore. Alla
prima accensione la sezione quindi chiede prima. Dice quanti MB mancano, da
dove arrivano e in quale cartella vanno. Con **Download** StyXmtr li scarica,
una barra mostra l'avanzamento e **Cancel** interrompe. Poi si apre la
finestra. La prima volta che sceglie una traduzione, la sezione chiede allo
stesso modo. Le dimensioni:

| Cosa | Dimensione | Fonte |
|---|---|---|
| Modello Turbo | 575 MB | huggingface.co |
| Modello Small | 191 MB | huggingface.co |
| Traduzione in tedesco | 717 MB | github.com |
| Traduzione in inglese | 753 MB | github.com |

Dopo, i modelli stanno nella cartella `StyXmtr/Modelle` della sua cartella
utente. StyXmtr controlla ogni file con una somma di controllo prima di usarlo.
Lo scaricamento è l'unica volta in cui Transcription va in rete. Il
riconoscimento e la traduzione li calcola il suo computer, e niente esce da lì.

StyXmtr traduce da tedesco, inglese, francese, italiano, spagnolo e olandese.
Verso il tedesco l'olandese passa per l'inglese, e questo costa un po' di
precisione. Transcription riconosce più lingue di quante ne traduca. Una riga in
un'altra lingua resta allora senza traduzione, e la riga di stato ne dice il
motivo.


### 5.9 Sezione CW Decoder

Il CW Decoder scrive come testo il CW ricevuto. Lavora sul Suo computer e non ha
bisogno di internet, né di un secondo programma, né di un cavo virtuale. Non c'è
nemmeno nulla da scaricare: il modello di riconoscimento è già dentro StyXmtr.

**Nota:** il CW Decoder è sperimentale. Il testo può essere sbagliato, soprattutto con
segnali deboli e manipolazione manuale irregolare. Controlli a orecchio un nominativo
prima di scriverlo nel log.

![La sezione CW Decoder. I nominativi sono in grassetto, il testo grigio alla fine può ancora cambiare.](images/it/cw_decoder.png)

Ecco come si usa:

1. Imposti CW, CW-R, CW-D o CW-R-D. Negli altri modi il decodificatore non legge, e la
   sezione lo segnala.
2. Apra la sezione con il pulsante **CW Decoder** e al suo interno faccia clic sul tasto
   **CW Decoder**. Un secondo clic lo spegne. Dopo ogni avvio di StyXmtr è spento.
3. Sintonizzi la stazione come ascolta di solito il CW. Non occorre centrare il tono
   con precisione. Il decodificatore lo cerca da solo e lo segue se si sposta
   lentamente.

Accanto al tasto si legge che cosa succede:

| Indicazione | Significato |
|---|---|
| *cerca un tono* | È in funzione, ma non sente manipolazione. |
| *tono a 612 Hz* | È la stazione che sta leggendo. |
| *in pausa, trasmissione propria* | Lei trasmette, nel frattempo riposa. |
| *3 s persi, il computer non riesce a stare al passo* | Il computer è sovraccarico, manca un pezzo di testo. |

**Il testo** compare direttamente nella sezione, preceduto dall'ora in UTC e dalla
frequenza in kHz. La riga più recente sta in basso. Ciò che sembra un
nominativo è in grassetto. La fine della riga in corso è grigia, perché può ancora
cambiare. Dopo due o tre secondi è definitiva. Una nuova riga comincia dopo una pausa,
con un'altra stazione, dopo la Sua trasmissione e quando cambia la frequenza di oltre
50 Hz. StyXmtr divide i passaggi molto lunghi dopo 300 caratteri. Se scorre verso
l'alto, l'elenco resta lì. Torna a seguire appena è di nuovo in fondo. **Copy**
mette tutto come testo negli appunti, **Clear** svuota l'elenco. StyXmtr conserva le
ultime 500 righe, ma solo fino alla chiusura.

Se chiude la sezione, il decodificatore continua a leggere in background. Ritrova il
testo quando la riapre. Per spegnerlo, faccia clic sul tasto **CW Decoder** nella
sezione.

**Più stazioni nel filtro.** Il decodificatore ne legge una sola alla volta. Prende il
tono manipolato più forte e preferisce i toni vicini al Suo pitch CW, 600 Hz di
fabbrica. Una portante continua la ignora. Se legge la stazione sbagliata, sintonizzi
quella desiderata sul Suo pitch CW o scelga un filtro più stretto.

**Che cosa sa fare e che cosa no.** Conosce le lettere dalla A alla Z, le cifre, il
punto, la virgola, la barra e il punto interrogativo. Non conosce le dieresi né i segni
di servizio come SK. Nelle nostre prove con segnali generati da 16 a 30 WPM ha letto
quasi senza errori fino a circa 8 dB sotto il rumore, misurati in 2,5 kHz di larghezza
di banda. A 12 dB sotto il rumore era già sbagliato un carattere su quattro. Con la
manipolazione manuale e su una banda affollata si aspetti più errori. Spesso allora i
caratteri sono giusti, ma non gli spazi tra le parole.

Il decodificatore non scrive la Sua trasmissione. Riprende un secondo dopo il rilascio
del PTT, così su QO-100 non finisce nel testo nemmeno la Sua eco dal satellite. Legge
sempre la ricezione principale, anche mentre ascolta un ricevitore di memoria.


## 6. VFO, bande e memorie

### 6.1 L'indicazione di frequenza

La grande indicazione mostra la frequenza di ricezione. Davanti compare quale VFO è attivo, **VFO A** o **VFO B**. Con lo Split attivo, dopo compare **RX**: il VFO mostrato riceve, l'altro trasmette. Appena trasmette in Split, l'indicazione passa al VFO che trasmette e ne mostra la frequenza con **TX**. Nel frattempo non si può sintonizzare. Con la rotella del
mouse sopra una cifra sintonizza esattamente quella posizione. Un clic su una
cifra fa della sua posizione il passo di sintonia per la rotella sulla
cascata, e la cifra risulta sottolineata. L'indicazione conta in kHz e scrive l'unità dopo le cifre. Le tre cifre dopo la virgola sono gli hertz, e uno spazio separa i gruppi di tre davanti: `10 489 750,000 kHz`. Sotto si legge in MHz su quale frequenza
trasmette, e su QO-100 anche l'uplink. Se è inserito un convertitore TX, segue anche la frequenza su cui trasmette il Pluto stesso. In questa riga anche i decimali sono in gruppi di tre: `10 489,750 000 MHz`. Anche il piè di finestra mostra la frequenza in MHz, con sei decimali.

Un clic nella metà superiore di una cifra alza la frequenza di quella
posizione, un clic nella metà inferiore la abbassa. La posizione diventa
anche il passo di sintonia.

Tenendo premuto il tasto del mouse sull'indicazione, dopo poco meno di un
secondo si apre un tastierino numerico. Nel campo c'è già la frequenza del
VFO, evidenziata in blu. Se comincia a digitare, la prima cifra sostituisce la
frequenza evidenziata. Per modificarla, clicchi nel punto da cambiare o ci
arrivi con i tasti freccia. Le nuove cifre entrano al cursore, **⌫** cancella
la cifra prima, Canc quella dopo. **MHz**, **kHz** e **Hz** scelgono l'unità,
anche prima della prima cifra. StyXmtr converte il numero nel campo, quindi la
frequenza resta la stessa. Solo **Invio**, in basso a destra, o il tasto Invio
del computer la applicano. Così 144,3 in **MHz** e **Invio** sintonizza
144,300 MHz. L'unità scelta è scritta sul tasto Invio, e StyXmtr la ricorda
per la volta successiva, insieme all'unità accanto al campo della frequenza
nel gruppo VFO. Ctrl+C mette negli appunti la parte evidenziata o, se non è
evidenziato nulla, tutto l'inserimento. Ctrl+V inserisce al cursore una
frequenza dagli appunti; sul Mac usi Cmd+C e Cmd+V. Gli spazi non danno
fastidio, il punto e la virgola valgono come separatore decimale e, se segue
un'unità, StyXmtr sceglie anche quella. Con il mouse, usi il tasto destro nel
campo: si apre un menu con **Taglia**, **Copia**, **Incolla** e
**Seleziona tutto**. **C**
cancella tutto l'inserimento, Esc o **Annulla** chiudono il tastierino. Può
trascinare il tastierino con il mouse dalla sua barra del titolo. Alla
prossima apertura torna al centro. Se la frequenza è fuori da ciò che StyXmtr
può ricevere, il tastierino resta aperto e lo dice.

Anche i tasti freccia sintonizzano. **Sinistra** e **destra** spostano la
sottolineatura di una posizione, **su** e **giù** cambiano la frequenza
esattamente di quel passo. Funziona finché nessun campo, cursore o elenco ha
bisogno dei tasti. Dopo Invio nel campo della frequenza o un clic su una cifra
tornano all'indicazione.

Se sintonizzate a passi di 100 Hz o più fini, StyXmtr mostra in alto a sinistra una vista fine, alla stessa altezza
e grande quanto gli strumenti a destra. Mostra la FI attorno al VFO, sopra come
spettro e sotto come cascata, metà e metà. La linea rossa è il VFO, le linee tratteggiate sono i bordi del filtro.
Il tratto parte dal VFO e copre il filtro impostato, da FIL0 a FIL3, fino al suo bordo esterno. In USB mostra esattamente la banda passante sopra il VFO, in LSB quella sotto, e in alto a sinistra si legge allora per esempio «0 … +2,80 kHz». Se il filtro sta da entrambi i lati del VFO, come in CW, AM o FM, va da bordo a bordo del filtro. Se sceglie un altro filtro, il tratto si adegua subito. Livello di riferimento, ampiezza e ripartizione tra spettro e cascata si regolano in *Impostazioni > Aspetto > Vista fine*; di fabbrica 0 dB, 60 dB e metà ciascuno. In WFM non c'è vista fine. Un clic nella vista fine sintonizza lì con 10 Hz di precisione, e
la rotella sopra continua a sintonizzare. Dieci secondi dopo l'ultimo passo di
sintonia sparisce da sola. Non importa con che cosa sintonizzate: rotella sul
bandscope, grande indicazione di frequenza, tasti freccia, un comando MIDI o la
console Logitech.

In *Impostazioni > Aspetto* la vista fine ha un titolo proprio, **Vista fine**. Se non Le serve, tolga lì la spunta da **Mostra durante la sintonia**. Di fabbrica è spuntata. Sotto regola **Livello rif.** (da −40 a +40 dB), **Ampiezza** (da 20 a 120 dB) e **Ripartizione spettro | cascata** (dal 15 all'85 %). Appena sposta una delle tre regolazioni, StyXmtr mostra la vista fine nel bandscope, anche senza la spunta, così vede subito l'effetto. Dopo 10 s senza altre modifiche scompare di nuovo. Per questo il Pluto deve essere collegato. La spunta e le tre regolazioni non fanno parte di nessun layout e si possono cambiare sempre, anche in un layout standard.

**Linee guida per i modi digitali:** Qui vede a colpo d'occhio se un segnale
digitale è al posto giusto. La vista fine mostra a questo scopo due linee
tratteggiate: lì devono trovarsi i due bordi del segnale. La striscia colorata
attorno a ogni linea indica di quanto può essere spostato. Sintonizzi in modo che
entrambi i bordi cadano nelle loro strisce, e il decodificatore potrà agganciare
il segnale. Naturalmente deve anche essere abbastanza forte.

StyXmtr mostra solo le linee che servono in quel momento:

* nei modi **RADE** e **RADE V2**, quelle del modo in uso,
* in USB-D e LSB-D, quelle di **HamDRM** o **ALT-Modem** finché il relativo
  pannello è aperto. Se sono aperti entrambi, vede le linee di tutti e due.

| Modo | Segnale nell’audio | Scarto ammesso |
|---|---|---|
| RADE V1 | 720 a 2230 Hz | ±50 Hz |
| RADE V2 | 1040 a 1950 Hz | ±30 Hz, con *AFC* ±85 Hz |
| HamDRM | 350 a 2830 Hz | ±140 Hz |
| ALT-Modem | 290 a 2810 Hz | ±320 Hz |

La vista fine mostra solo ciò che il filtro lascia passare. Con FIL 0, che StyXmtr
imposta passando a USB-D o LSB-D, ci sta tutto. Con un filtro più stretto può
mancare la linea superiore.

Per HamDRM si regoli sul bordo inferiore. È sempre quasi nello stesso punto,
mentre un segnale più stretto finisce in alto fino a 350 Hz prima.

### 6.2 VFO A e B, RIT e XIT

**VFO A** e **VFO B** commutano tra due frequenze. **A = B** copia A in B,
**B = A** il contrario, **A ⇄ B** li scambia. I VFO possono stare su bande
diverse. **Split** ascolta su un VFO e trasmette sull'altro.

**RIT** sposta solo la ricezione, fino a ±2500 Hz a passi di 10 Hz. Con esso
recupera una stazione senza lasciare la Sua frequenza di trasmissione. Su
QO-100 è il caso normale, perché il LNB dell'altra stazione si sposta con la
sua temperatura. **XIT** sposta allo stesso modo solo la trasmissione. Un
clic attiva o disattiva RIT o XIT, una pressione lunga riporta lo
scostamento a 0 Hz.

### 6.3 Auto-VFO e Auto-RIT

Entrambi esistono in USB e LSB su QO-100.

**Auto-VFO** porta una volta il VFO sulla portante dell'altra stazione.
Sintonizzi approssimativamente un segnale vocale e prema il pulsante. StyXmtr
valuta subito gli ultimi cinque secondi di ricezione e, se serve, ascolta
fino a 15 secondi in più. Quando il risultato è chiaro, il VFO salta e il
trasmettitore lo segue. Senza un risultato chiaro il VFO resta dov'è.
L'indicazione dice allora *ambiguo* o *nessuna voce*.

**Auto-RIT** attiva il RIT e corregge lo scostamento finché l'altra stazione
parla. Il trasmettitore resta sul VFO. Se porta il VFO su un'altra stazione,
Auto-RIT ricomincia lì da capo.

### 6.4 Sezione Memory

I tasti memoria **M1**, **M2** e così via memorizzano frequenza, modo, filtro, NR e SQL. Un
tasto occupato mostra la sua frequenza, e la cascata mostra un indicatore con
una linea in quel punto. Un clic su un tasto occupato sintonizza lì e riporta filtro, NR e SQL come erano al momento della memorizzazione.

Per memorizzare tenga premuto il tasto per circa un secondo. Se era già occupato, StyXmtr lo
sovrascrive. Un tocco breve su **Clr** seguito da un tasto cancella solo quel tasto. Se
tiene premuto **Clr** per circa un secondo, StyXmtr cancella tutte le
memorie. Con **+** e
**−** imposta quanti tasti ci sono, da 8 a 50.

#### Ricevitori Memory

Un ricevitore Memory Le permette di tenere d'occhio e d'orecchio una frequenza mentre il VFO è altrove. Gli otto ricevitori da MR1 a MR8 stanno nella colonna sul bordo sinistro della finestra principale, sotto l'intestazione «Ricevitori Memory». Hanno una memoria propria e non hanno nulla a che fare con i tasti memoria M1, M2 e così via. In **Impostazioni > Aspetto** potete metterli anche nella colonna destra (sezione 10, ordine delle colonne).

![Due ricevitori Memory: MR1 sul faro CW inferiore, MR2 sul faro centrale. In questo momento si sente MR2, per questo il suo pulsante dell'altoparlante è verde.](images/it/memory_rx.png)

Per occupare un ricevitore, sintonizzi il VFO e tenga premuto per circa un secondo il pulsante **MR1** (fino a **MR8**) del ricevitore desiderato. StyXmtr vi memorizza frequenza, modo, filtro, NR e SQL e lo accende. Lo SQL memorizzato vale allora anche per l'audio di questo ricevitore. Ciò che era già memorizzato viene sovrascritto. Dall'alto in basso ogni ricevitore mostra:

- finché è acceso, un piccolo Bandscope: spettro e cascata ±3 kHz attorno alla sua frequenza, come la metà sinistra della sezione Dettaglio, con il filtro. Per farlo StyXmtr calcola un ricevitore a parte, e la ricezione principale non se ne accorge. Livello di riferimento, ampiezza e ripartizione si regolano per tutti i ricevitori insieme in *Impostazioni > Aspetto > Ricevitori Memory*; i cursori del Bandscope grande non li influenzano. Colori, smussamento e Levels vengono dal Bandscope grande. Il Bandscope è sempre alto 85 pixel. Se non tutti i ricevitori entrano nella finestra, la colonna scorre con la finestra.
- una fila di tre pulsanti. Tutto a sinistra il pulsante largo **MR1**. Se è memorizzata una frequenza, il pulsante la mostra. Un clic spegne il ricevitore e lo riaccende, i suoi dati restano. Una pressione lunga memorizza di nuovo il VFO. Lasci il mouse sul pulsante per vedere modo, filtro, NR e SQL. Il pulsante dell'altoparlante mantiene il suo audio, ne parliamo in «Ascoltare». A destra **MR > VFO** sintonizza il VFO sul ricevitore, e sente di nuovo la ricezione principale.

Se Le servono meno ricevitori, scelga un numero più piccolo in **Impostazioni > Aspetto**, alla voce **Numero di ricevitori Memory**. La colonna mostra allora solo da MR1 fino a quel numero. I ricevitori nascosti riposano, ma mantengono frequenza e impostazioni e tornano non appena aumenta il numero.

Ogni ricevitore acceso costa un po' di potenza di calcolo, su un normale PC Windows circa il 3 % di un core della CPU. Uno spento non costa nulla, anche se conserva ancora una frequenza. Finché non ascolta un ricevitore, StyXmtr calcola per lui solo il valore S, il S/N e il Bandscope. L'audio con demodulatore e NR lo calcola solo quando Lei ascolta o quando il ricevitore suona su un cavo audio o via TCI. Se il computer è al limite, spenga i ricevitori che al momento non Le servono.

La colonna scorre con il resto della finestra principale tramite la sua barra di scorrimento; non ne ha una propria. Un clic sull'intestazione «Ricevitori Memory» chiude i ricevitori. Se Le serve spazio, chiuda l'intera colonna con il pulsante **<** a sinistra sopra il Bandscope. Se i ricevitori stanno a destra, è il tasto a destra sopra il Bandscope. In entrambi i casi i ricevitori continuano a funzionare e sente di nuovo la ricezione principale. Con **>** riapre la colonna, così come memorizzando un ricevitore via MIDI o console. Finché la colonna è aperta, la finestra principale è più larga di 297 pixel, così tutto il resto mantiene il suo spazio abituale.

**Ascoltare:** Finché il puntatore resta su un ricevitore acceso, lo sente al posto della ricezione principale, e il suo pulsante dell'altoparlante diventa verde. Se sposta il mouse, torna la ricezione principale. Con il pulsante dell'altoparlante mantiene l'audio anche quando il mouse si sposta. Un secondo clic lo rilascia, e il pulsante dell'altoparlante di un altro ricevitore subentra. Su uno schermo touch basta toccare il pulsante dell'altoparlante. Volume e AF Mute valgono come per la ricezione principale.

Nei modi dati (USB-D, LSB-D, CW-D, CW-R-D) sente sempre la ricezione principale. Così WSJT-X non riceve mai l'audio sbagliato. Anche Recording e Transcription prendono sempre la ricezione principale.

**Limiti:** Un ricevitore sente solo ciò che il Pluto riceve comunque. A 1,344 MS/s sono circa ±537 kHz attorno al centro della gamma di ricezione, a 0,768 MS/s circa ±307 kHz. L'intero transponder a banda stretta ci sta in entrambi i casi. Se la frequenza è fuori, per esempio su un'altra banda, il Bandscope mostra «Offset del VFO troppo grande». Quando il VFO torna, riprende da solo. Su una banda diretta il ricevitore resta in pausa durante la trasmissione, come la ricezione principale. WFM non esiste nel ricevitore Memory, e con RADE vede il segnale ma non sente nulla.

**Se compare «Offset del VFO troppo grande»:** La radio riceve solo un pezzo di banda alla volta, come una finestra da cui si guarda la strada. Questa finestra si sposta con il VFO. Un ricevitore Memory resta invece sulla sua frequenza. Se allontana troppo il VFO, quella frequenza non è più nella finestra e compare il messaggio. Non c'è nulla di rotto, e la frequenza memorizzata rimane.

Fin dove arriva dipende dalla frequenza di campionamento:

| Frequenza di campionamento | Larghezza della finestra | Distanza tra VFO e MR |
|---|---|---|
| 0,768 MS/s | 610 kHz | fino a 460 kHz |
| 1,344 MS/s | 1080 kHz | fino a 810 kHz |
| 2,304 MS/s | 1840 kHz | fino a 1380 kHz |
| 3,072 MS/s | 2460 kHz | fino a 1840 kHz |

Fino a questa distanza il ricevitore Memory riceve di sicuro, che si trovi sopra o sotto il VFO. StyXmtr dispone la finestra in modo che ci stiano sia il VFO sia il ricevitore Memory. Se sono accesi più ricevitori Memory, devono stare insieme al VFO in una sola finestra, altrimenti uno resta fuori. Durante la trasmissione e durante una registrazione I/Q, StyXmtr non sposta la finestra apposta per un ricevitore Memory.

Riavvicini il VFO alla frequenza del ricevitore Memory e questo riprende da solo. Se le serve stabilmente più distanza, scelga una **Frequenza di campionamento** più alta (capitolo 10). Un RTL-SDR arriva al massimo a 2,304 MS/s.

**Un cavo audio proprio:** Ogni ricevitore Memory può passare il suo audio anche a un altro programma, per esempio a un secondo decodificatore. In **Impostazioni > Aspetto > Ricevitori Memory** scelga in **Cavo audio virtuale** un cavo virtuale (per esempio VB-Cable) per MR1, MR2 e così via, e imposti lo stesso cavo come ingresso nell'altro programma. Il ricevitore suona lì finché è acceso. Il pulsante dell'altoparlante, il volume e AF Mute non cambiano nulla: il cavo riceve sempre l'audio completo. Continua anche nei modi dati. Dia a ogni ricevitore un cavo proprio, altrimenti gli audio si mescolano. Se il cavo scelto manca, il ricevitore lì resta muto e non passa all'altoparlante.

**Una porta TCI propria:** Invece di un cavo, un ricevitore Memory può usare anche TCI, per esempio per un secondo WSJT-X accanto alla ricezione principale. In **Impostazioni > Aspetto > Ricevitori Memory** spunti il ricevitore in **Server TCI**. Di fabbrica MR1 ha la porta 50011, MR2 la 50012 e così via fino alla 50018. In WSJT-X scelga *TCI Client RX1* come per la ricezione principale, ma inserisca la porta di questo ricevitore, per esempio `127.0.0.1:50011`. Ogni WSJT-X in più ha bisogno di una propria istanza (opzione di avvio `--rig-name`).

Il programma riceve l'audio e l'S-meter di questo ricevitore e può sintonizzarlo: frequenza, modo, larghezza del filtro, NR e squelch. Ciò che imposta resta nel ricevitore Memory e **sostituisce i valori salvati**. Il VFO rimane dov'è. Da questa porta non si trasmette, nemmeno con TX Tune, e i dati I/Q ci sono solo sul server TCI in *Interfacce*. Il ricevitore deve contenere una frequenza ed essere acceso, altrimenti la porta segnala una radio spenta. Il pulsante dell'altoparlante, il volume e AF Mute non cambiano l'audio. Se è troppo basso o troppo alto, usi il **Livello RX** in *Interfacce*, che vale per tutte le porte TCI.

StyXmtr ricorda gli otto ricevitori e all'avvio successivo riaccende quelli che erano accesi. Tutto questo funziona anche quando il Pluto è collegato al Pi e StyXmtr si connette via rete. L'audio di ogni ricevitore che sta ascoltando o che suona su un cavo audio o via TCI costa allora circa 96 kB/s in più.

### 6.5 Bande

![Su 2 m non c'è un faro. La scala usa S9 = −93 dBm secondo la IARU Regione 1.](images/it/main_2m.png)

L'elenco **Banda** salta su **QO-100** oppure su 2 m, 70 cm, 23 cm e 13 cm.
Su QO-100 StyXmtr torna all'ultima frequenza usata lì.

Sulle bande dirette, la frequenza mostrata è quella all'antenna, senza LNB e
senza transponder. Lì la correzione con il faro è sospesa. Il Pluto ha una
macchia spuria al centro della sua finestra di ricezione, la cosiddetta
componente continua, un po' come un granello di polvere al centro
dell'obiettivo di una fotocamera. StyXmtr colloca quindi la finestra in modo
che questa macchia non cada sulla Sua frequenza, e la sposta non appena Lei
esce dal bordo.

Fuori dalle bande radioamatoriali StyXmtr riceve soltanto. Compare allora
*solo ricezione*.

Convertitori e LNB si inseriscono in *Impostazioni > Radio*
(capitolo 10).


## 7. Trasmettere

Il pulsante PTT nella barra laterale passa in trasmissione e ritorna. Il
tasto **^** a sinistra dell'1 (su una tastiera tedesca) fa lo stesso: una
pressione passa in trasmissione, la successiva torna in ricezione. Non scrive
alcun carattere. Funziona su Windows e sul Mac.

USB, LSB e RADE si trasmettono ovunque la trasmissione sia consentita.
StyXmtr trasmette la **CW** solo sulle bande dirette, come portante
manipolata. Il PTT resta attivo 0,8 secondi dopo il rilascio, perché nessun
relè sbatta tra due caratteri. Su QO-100 in CW c'è solo l'aiuto all'accordo.
Anche **AM** e **N-FM** funzionano solo sulle bande dirette, perché il
transponder a banda stretta consente al massimo 2,7 kHz di larghezza di
banda. La **WFM** è solo in ricezione.

Ogni trasmissione finisce al più tardi con il timer PTT, di fabbrica dopo
5 minuti di fila. Vale allo stesso modo per il pulsante, il tasto **^**, VOX,
pedale, MIDI e console (sezione 10). La barra **PTT** sotto gli strumenti
mostra quanto tempo resta (sezione 4.2).

Il CW su QO-100 funziona comunque con un programma CW, nei modi **CW-D** e
**CW-R-D** (paragrafo 9.6). StyXmtr trasmette allora il tono del programma
come in USB-D.

**Simplex sulle bande dirette:** su 2 m, 70 cm, 23 cm e 13 cm il ricevitore
sentirebbe durante la trasmissione solo il Suo segnale. StyXmtr quindi lo
silenzia del tutto mentre trasmette e ferma la cascata. Dopo il rilascio la ricezione resta muta ancora per circa mezzo secondo, finché il Pluto ha trasmesso tutto. Poi audio e cascata riprendono.

Su QO-100 si resta in duplex, a meno che la radio non sia impostata su *Simplex* (sezione 3.1): si sente attraverso il satellite. Quanto debba
essere basso quel ritorno lo imposta con *Muto RX in TX*.

### 7.1 Sezione Tune

Tre titoli ordinano la sezione: *Potenza di sintonia* sopra la potenza TX-Tune,
*Segnali di prova* sopra i pulsanti dei segnali e *Calibrazione dell'offset TX
QO-100* sopra **QTOC**. QTOC sta per QO-100 TX Offset Calibration. Questo gruppo
compare solo quando è scelta la banda 13 cm/3 cm.

A sinistra **Potenza TX-Tune** imposta la potenza, e accanto si legge subito
quanti dBm ne risultano. A destra i segnali stanno in tre colonne. Nella prima
c'è **Sine** (seno, 1000 Hz). La seconda colonna ha **Two-tone** (due toni, 700
e 1900 Hz) e **Pulsed tone** (tono pulsato, 1000 Hz, 100 ms acceso, 400 ms
spento), la terza **Noise** (rumore, da 0 a 3000 Hz) e **Speech noise**
(rumore vocale). In una quarta colonna ci sono **QTOC** e
**Apply offset** per la calibrazione TX descritta più sotto.

Il rumore è bianco: fino a 3000 Hz tutte le frequenze hanno la stessa forza.
Il rumore vocale ha lo spettro medio di una voce. Sotto 100 Hz e sopra 500 Hz
scende di 6 dB per ottava, quindi a 2500 Hz sta circa 12 dB sotto i 400 Hz.
Entrambi hanno lo stesso valore efficace, con picchi circa 12 dB più in alto.
Caricano l'amplificatore più o meno come una voce compressa, in media circa
9 dB meno del seno a parità di potenza TX-Tune. Per misurare la linearità il
segnale a due toni resta quello giusto.

Come per QTOC, un segnale di prova esce solo su una frequenza libera. Dopo la
pressione, StyXmtr ascolta per 2 secondi il canale che il segnale occuperebbe:
la larghezza del modo sulla frequenza di trasmissione, con 250 Hz di margine per
lato. Se un tratto di 500 Hz supera il rumore di 2 dB o più, StyXmtr non
trasmette e indica il motivo sotto i tasti. Altrimenti il segnale esce. Se
StyXmtr sta già trasmettendo, per esempio con il PTT premuto, non ascolta. La
seconda pressione sullo stesso tasto torna in ricezione, anche durante l'ascolto. Se durante la trasmissione preme un altro tasto, cambia solo il
segnale, quindi ne esce sempre uno solo. Il tasto premuto si illumina e
sotto i tasti scorre il tempo restante: dopo 90 secondi StyXmtr torna da solo in
ricezione.

Se attivate il PTT durante il Tune, il Tune si ferma subito. Non importa se
usate il pulsante, il tasto **^**, il pedale, VOX, MIDI, la console o il tasto
CW. Esce allora solo il vostro segnale, mai entrambi insieme. Vale anche
mentre StyXmtr ascolta ancora il canale prima del segnale di prova.

**PWR** e **Potenza TX-Tune** usano la stessa scala: 100 % è la potenza
massima, 0 % sono −37 dBm, appena sopra la soglia da cui il Pluto trasmette.
In mezzo le percentuali si distribuiscono in modo uniforme in dB. Se la
potenza massima è impostata a −12 dBm, per esempio, 100 % dà esattamente
−12 dBm e 50 % dà −24,5 dBm.

#### Calibrare l'offset TX

Un Pluto senza clock GPS trasmette un po' a lato della frequenza impostata. Il
beacon corregge la ricezione, ma non il trasmettitore. Di quanto si sposta lo
misura StyXmtr da solo: **QTOC** trasmette per poco più di 4 secondi
un segnale di misura via QO-100 e cerca il proprio eco nel downlink.

Il segnale di misura esce con la potenza di **Tune-PWR**. Prima abbassi molto
la Tune-PWR, altrimenti il segnale si distorce. Lo ricorda anche la riga
accanto a **QTOC**. Finché QTOC trasmette, *On Air* si accende nella barra di
stato e il tasto PTT è rosso.

Il segnale di misura è un segnale PSK a spettro espanso, largo 1500 Hz, con il
centro 1500 Hz sopra la frequenza di trasmissione (sotto in LSB). Lo immagini
come un rumore leggero con un'impronta digitale: nel waterfall si nota appena,
eppure StyXmtr lo riconosce con sicurezza. Il segnale porta il suo nominativo e
un numero di passata. Così StyXmtr non scambia l'eco né con altre stazioni né
con una passata precedente, e la valutazione sa che l'eco è il suo. Il
nominativo si inserisce in Impostazioni, **Radio**. Se il campo resta
vuoto, StyXmtr prende quello registrato. Se non c'è, StyXmtr lo chiede
direttamente nella riga alla prima pressione su **QTOC**: scriva il nominativo,
prema **Start** e la passata comincia. Il nominativo resta salvato.

Prima di trasmettere StyXmtr controlla alcune cose. Il beacon deve essere
agganciato e il modo deve essere USB o LSB. Se il beacon non è ancora
agganciato, **QTOC** non accetta la pressione e lo dice nella riga accanto. La
frequenza di trasmissione e il campo di ricerca (±5 kHz) devono stare nella
parte SSB del band plan. Vale anche il segmento per i modi digitali fino a
2700 Hz di banda, in uplink da 2400,080 a 2400,150 MHz (downlink da 10489,580 a
10489,650 MHz). Il segnale di misura è largo 1500 Hz e ci sta. Anche la
correzione con il beacon deve essere attiva (*Impostazioni > Radio*),
altrimenti StyXmtr misurerebbe anche la deriva dell'LNB. Se è spenta, **QTOC**
non accetta la pressione e lo dice nella riga accanto. Se viene spenta durante
un giro, StyXmtr smette di trasmettere. Il canale deve essere libero; StyXmtr lo
ascolta per 2 secondi. StyXmtr non controlla quanto forte arriva il suo eco; la
potenza dipende da lei. Si trasmette con la potenza TX-Tune. Meglio partire
basso: l'eco può stare sotto il rumore. All'avvio StyXmtr spegne RIT,
Auto-RIT e NR, così non falsano la misura. La compensazione offset resta com'è:
si misura ciò che manca ancora in aggiunta. USB diventa USB-D e LSB diventa
LSB-D, così il segnale di misura esce senza compressore. Finito il passaggio, StyXmtr
rimette modo, RIT, Auto-RIT e NR come prima.

Quanto vicino al beacon centrale (10489,750 MHz) si può usare QTOC? Intorno a
esso sono liberi da 10489,655 a 10489,740 MHz e da 10489,765 a 10489,845 MHz.
Tutta la finestra in cui può cadere l'eco deve stare dentro uno di questi
intervalli. Si estende 6 kHz per lato dal centro del segnale: 5 kHz di campo di
ricerca e 1 kHz per metà della larghezza del segnale con un po' di margine. In
USB il centro del segnale sta 1,5 kHz sopra il VFO. Sotto il beacon il VFO può
quindi stare al massimo su 10489,7325 MHz, 17,5 kHz sotto. Sopra, QTOC funziona
da 10489,7695 MHz in su, 19,5 kHz sopra. In LSB il centro del segnale sta
1,5 kHz sotto il VFO; allora valgono al massimo 10489,7355 MHz e almeno
10489,7725 MHz. Se il VFO è più vicino al beacon, QTOC non trasmette e la riga
accanto dice da dove a dove arriverebbe il segnale.

XIT resta acceso durante la misura. Con XIT può portare un grosso errore di
trasmissione dentro il campo di ricerca: StyXmtr cerca l'eco intorno alla
frequenza del VFO, ma il segnale di misura esce spostato del valore XIT. Se il
suo eco arriva per esempio 7 kHz troppo in alto, imposti XIT a −2500 Hz. Così
cade a 4,5 kHz dalla frequenza del VFO, dentro il campo di ricerca. La proposta
tiene già conto dello scostamento XIT.

Durante la passata la riga accanto dice che cosa sta succedendo. Una seconda
pressione su **QTOC** interrompe, e il trasmettitore è subito libero.
PTT, Tune e cambi di frequenza sono bloccati finché la calibrazione è in corso.

Alla fine la riga mostra lo scostamento misurato, il rapporto segnale/rumore
C/N0 e l'offset TX proposto. StyXmtr non applica nulla da solo. Solo
**Apply offset** inserisce la proposta come offset TX (Impostazioni, Radio), e vale subito. Subito dopo StyXmtr avvia da solo una passata di controllo
con il nuovo offset. Se lo scostamento resta entro 5 Hz, la riga diventa verde e
il trasmettitore è calibrato. Poiché RIT e XIT erano impostati sul vecchio
errore di trasmissione, StyXmtr porta entrambi gli scostamenti a 0. Solo ora,
prima del giro di controllo, spegne XIT, perché il suo scostamento fa ormai
parte del nuovo offset TX. RIT e XIT restano spenti dopo il giro di controllo.

Se StyXmtr non trova l'eco, la riga ne dà il motivo e non c'è proposta. Di
solito la potenza TX-Tune è troppo bassa, il canale è occupato oppure lo
scostamento supera 5 kHz. Un eco debole non deve arrivare senza errori: StyXmtr
confronta gli 80 bit con ciò che ha inviato, e bastano 64 corrispondenze. Un
segnale estraneo ne indovina in media solo 40. Il Pluto deve comunque erogare
abbastanza potenza. In una stazione con Pluto e parabola, StyXmtr ha letto l'eco
con sicurezza tra −12 dBm e 0 dBm di uscita. Se un passaggio finisce senza
risultato, StyXmtr conserva la registrazione di ricezione nella cartella
StyXmtr/QTOC; restano le ultime dieci. Servono a ricostruire un guasto.

A volte QTOC segnala per esempio: «La frequenza di trasmissione si è spostata
durante la misura (5,8 Hz, ammessi 5,0 Hz). Misura scartata, ripeta QTOC.»
Questa misura riguarda il preambolo. Il preambolo è l'inizio del segnale di misura,
poco più di un secondo di portante pura. StyXmtr ne misura la frequenza in
ciascuno dei suoi quattro quarti. Se i quarti distano più di 5 Hz, il
trasmettitore si è spostato durante la misura. StyXmtr allora non si fida del
risultato e non propone alcun offset. La causa abituale: un Pluto senza clock
esterno si scalda in trasmissione e deriva di qualche hertz. In una stazione che
per il resto misurava correttamente furono una volta 2,9 Hz. Prema
semplicemente ancora una volta **QTOC**; un Pluto già caldo deriva meno. Con un
riferimento stabile, un GPSDO o un clock esterno, la deriva non compare
affatto.

Sotto **Apply offset** c'è **QTOC-Decode**. Con la casella spuntata, StyXmtr
legge anche i segnali di misura QTOC di altre stazioni sulla frequenza
impostata. Cerca dove si troverebbe un segnale trasmesso da quella frequenza,
1500 Hz sopra (sotto in LSB), per ±3 kHz. Quando StyXmtr riconosce un frame, il
nominativo compare in verde sopra il bandscope, proprio sopra la frequenza di
trasmissione (VFO) della stazione, cioè 1500 Hz sotto il centro del segnale
(sopra in LSB), come il marcatore FreeDV e i marcatori di memoria. Dopo
5 secondi scompare. Un clic sopra sintonizza la frequenza da cui la stazione ha
trasmesso. Anche la propria eco compare lì quando si preme **QTOC**.

Con un'altra stazione StyXmtr non sa in anticipo che cosa contiene il frame. Per
questo qui conta solo un frame con somma di controllo corretta, e il segnale
deve essere un po' più forte della propria eco. StyXmtr esamina gli ultimi
8 secondi ogni 3 secondi, quindi il nominativo compare qualche secondo dopo la
fine del frame. La casella viene ricordata e agisce solo su QO-100. Il capitolo
16 descrive con precisione come è fatto il segnale, così anche altri programmi
possono trasmettere e leggere QTOC.

### 7.2 Sezione Trasmissione

![La sezione Trasmissione con le sue tre colonne.](images/it/rig_tx.png)

La sezione ha tre colonne. La potenza di trasmissione si imposta con **PWR**
nella barra laterale, sotto il titolo Transmit (paragrafo 4.1).

Nella prima colonna stanno i comandi che aiutano la Sua voce a farsi sentire. Il **Compressore**
alza le sillabe deboli e tiene a freno quelle forti. **Compressione** ne
imposta l'intensità, da 1 a 10. Nella seconda colonna, **Clipping** taglia inoltre i picchi più
alti, da 0 a 10 dB. Con **Clipping sull'inviluppo** StyXmtr non taglia i
singoli campioni ma il contorno del segnale, e poi filtra di nuovo sulla Sua
banda laterale. Così il Suo segnale diventa più forte senza che la
distorsione finisca accanto alla Sua banda laterale.

La terza colonna dà forma al suono. **TBW** sceglie la larghezza di banda in
trasmissione: *WIDE* da 100 a 2900 Hz, *MID* da 300 a 2700 Hz, *NAR* da 500 a
2500 Hz. **Presenza** alza o abbassa gli acuti, da −6 a +10 dB.
**High-pass** (passa-alto) taglia i toni bassi al di sotto di un valore tra 100 e 300 Hz, come ronzii o rumori di
passi, oppure è spento.

Se ha configurato un tasto in *Impostazioni > Tasto CW*, a destra compare una
quarta colonna: **CW WPM** imposta la velocità del keyer, da 5 a 60 parole al
minuto.

**ANT TX** sta nella barra laterale sopra Mode, non appena il vostro Pluto ha
due trasmettitori (firmware `2r2t`) e la trasmissione è abilitata. Scegliete *ANT TX1* o
*ANT TX2*, e StyXmtr ricorda la scelta per ogni banda, separata dall'antenna di
ricezione. Commuta solo mentre non trasmettete. Se cambiando banda serve l'altro
trasmettitore, StyXmtr commuta poco prima della prossima trasmissione. Il
trasmettitore non in uso resta chiuso del tutto (−89,75 dB). L'indicazione di
potenza è tarata per TX1; conviene misurare una volta se TX2 eroga lo stesso. Anche questo richiede la modalità 2R2T.

### 7.3 Sezione Audio

Questa sezione è un piccolo mixer per il Suo microfono.

A sinistra c'è il **Microfono** con l'indicatore di livello. **+20 dB** aiuta i
microfoni poco sensibili, e il **Guadagno** accanto va da −20 a +30 dB.

Accanto c'è l'**Equalizzatore**, con un taglio dei bassi e undici bande da
±12 dB ciascuna, tra microfono e trasmettitore. Salva le Sue impostazioni come
**preset** con un nome, le richiama o le elimina. Il preset *Flat* porta tutte
le bande a 0 dB e non si può sovrascrivere. L'elenco mostra il preset che vale
in quel momento, anche dopo un riavvio. Se poi sposta un cursore, torna a
comparire «– Preset –».

Il cursore **Low**, a sinistra dell'equalizzatore, è il taglio dei bassi, un
filtro dolce contro calpestio e rimbombi da 50 a 300 Hz (50 significa spento).
Somiglia a **High-pass** della sezione Trasmissione, ma si trova altrove. Low
agisce all'inizio del percorso del microfono, prima del guadagno e del VOX.
Così passi, colpi sul tavolo o ronzio non attivano più il VOX, e anche Monitor
e Recording sentono il taglio. Low appartiene al set AF, quindi ogni microfono
ha il suo valore. L'high-pass sta più avanti, nella catena di trasmissione prima
del compressore, e taglia in modo ripido. Per ciò che trasmette di solito basta
da solo: con high-pass a 150 Hz e TBW *MID* da 300 Hz, un Low sotto i 300 Hz
cambia ben poco del segnale trasmesso. Le bande da 100 a 280 Hz non tagliano
nulla; alzano o abbassano soltanto la loro zona.

A destra dell'elenco dei preset c'è **Monitor**. Con esso sentite il
microfono sull'uscita audio così come andrebbe in onda: dopo Mic NR,
equalizzatore e guadagno. Regolate quindi l'equalizzatore senza trasmettere.
Usate le cuffie, altrimenti l'altoparlante rientra nel microfono. Il volume AF
vale anche per il monitor. Dopo ogni avvio è spento.

A destra dell'equalizzatore c'è il **VOX**. Passa da solo in trasmissione quando parla, così non
Le serve alcun tasto. **Soglia** stabilisce a quale livello ciò avviene (−70
a 0 dBFS). **Ritardo** tiene il PTT fino a 2 secondi dopo l'ultimo suono,
perché non cada nelle brevi pause. **Anti-VOX** impedisce che l'altra
stazione, uscendo dall'altoparlante, faccia scattare il VOX. Per farlo,
StyXmtr confronta ciò che entra nel microfono con ciò che esce
dall'altoparlante. Più alto imposta l'anti-VOX (0 a 100 %), più chiaramente
la Sua voce deve sovrastare l'audio di ricezione. 0 lo disattiva.

Più a destra ci sono i pulsanti **RX Mute**, **Roger beep** e **CW ID**. Li fornisce tutti e tre StyXmtr stesso, non il Pluto. **RX Mute** abbassa la ricezione su QO-100 durante la trasmissione, e **Prof. muto** stabilisce di quanto: 100 % significa muto. Sulle bande dirette la ricezione è comunque del tutto muta in trasmissione. **Roger beep** aggiunge un breve tono Quindar al rilascio del PTT, in USB e LSB, e **Livello beep** ne regola il volume, da −60 a 0 dB (predefinito −10 dB). **CW ID** invia invece il suo nominativo in Morse, come tono a 650 Hz e alla velocità impostata in *Tasto CW* come WPM. Il nominativo viene da *Impostazioni > Radio*; senza nominativo il pulsante resta grigio. La CW ID ha il suo **Livello ID**. Il PTT resta premuto finché il nominativo è uscito, poco più di tre secondi per sei caratteri a 20 WPM. Se preme di nuovo il PTT prima, StyXmtr interrompe la CW ID. Finché dopo il rilascio escono ancora il Roger beep o la CW ID, il pulsante PTT mostra **PTT Roger-Peep** o **PTT CW-ID**. Poi torna a mostrare **PTT**. Vale un solo tipo alla volta: attivando **CW ID** si spegne **Roger beep**, e viceversa. Ogni cursore sta sotto il suo pulsante. Con il VOX non c'è né roger beep né CW ID.

Tutto ciò che sta in questa sezione appartiene al set AF attivo (paragrafo 4.1):
+20 dB, guadagno, equalizzatore con taglio dei bassi e preset, VOX con soglia,
ritardo e anti-VOX, RX-Mute con la sua profondità e Roger-Peep e CW-ID,
ciascuno con il suo livello. Il titolo dice quale set vale, per esempio *Audio (set AF 1)*. Quando
commuta, StyXmtr deposita i valori presso il vecchio set e riprende quelli del
nuovo. Un set mai usato parte con i valori che valgono in quel momento.

Altoparlante e microfono dei due set si scelgono in *Impostazioni > Audio*.

### 7.4 Impostazioni ricordate

StyXmtr ricorda quasi tutto per l'avvio successivo: frequenza, modo,
ricezione, trasmissione, microfono, VOX, equalizzatore, sezioni aperte e
posizione della finestra. Solo AF Mute, Mic Mute e l'aiuto all'accordo sono
di nuovo spenti dopo l'avvio. Nemmeno RADE viene ricordato: se chiude StyXmtr in RADE o RADE V2, la volta successiva parte in USB.

### 7.5 Sezione Voice-Keyer

Il voice-keyer ha otto memorie, da M1 a M8. Con **●** registra, fino a 30
secondi, e un secondo clic termina la registrazione. Un clic sulla memoria la
trasmette subito. Con **Ripeti** riparte all'infinito, con una **Pausa** da 1
a 120 secondi in mezzo. Un clic durante la trasmissione la interrompe.

Il voice-keyer registra il segnale audio così come lo fornisce il PC. StyXmtr
non lo elabora strada facendo: né i +20 dB, né il guadagno, né
l'equalizzatore agiscono sulla registrazione. Solo in trasmissione prende il
posto del microfono e passa per le stesse impostazioni della Sua voce. Se più
avanti cambia l'equalizzatore, quindi, anche le registrazioni salvate suonano
diverse, senza che debba registrarle di nuovo.

Le registrazioni sono salvate come `m1.wav` fino a `m8.wav` nella cartella
`VoiceKeyer` accanto a `StyXmtr.ini`, cioè in `~/StyXmtr/VoiceKeyer`, su
Windows `C:\Users\<nome>\StyXmtr\VoiceKeyer`. Se ha già registrato con una
versione precedente, StyXmtr copia lì quelle registrazioni una volta, al primo
avvio. La vecchia cartella resta com'è.

Ogni registrazione è un file WAV: PCM, mono, 16 bit, 16 kHz. In questo formato
può anche mettere nella cartella annunci propri, per esempio da un editor
audio, con il nome della memoria, quindi `m3.wav` per M3. Un file in un altro
formato StyXmtr lo mostra come memoria vuota e non lo riproduce.

### 7.6 Sezione FreeDV: RADE

RADE è la voce digitale di FreeDV. Una rete neurale impacchetta la Sua voce in
un segnale dati e la spacchetta di nuovo al ricevitore. Scelga **RADE** o
**RADE V2** e parli come in SSB. Entrambi i lati devono usare la stessa
versione.

**Nota:** FreeDV ha rilasciato RADE V1 e V2 come forme d'onda definitive
nel dicembre 2026. StyXmtr calcola con rade_c 2.0.0, la versione C ufficiale.
StyXmtr non è ancora stato verificato con il FreeDV 3.0 definitivo, perché quel
programma deve ancora uscire.

In ricezione la sezione indica se RADE è agganciato, insieme allo
scostamento di frequenza e al rapporto segnale/rumore. RADE ha bisogno di
molta più potenza di un tono per arrivare con sicurezza.

RADE V2 si aggancia solo se il segnale è al massimo circa 31 Hz fuori dalla
frequenza attesa. Se è più lontano, fino a circa 90 Hz, la sezione mostra
*fuori sintonia, VFO più alto* o *fuori sintonia, VFO più basso*. Di fabbrica
qui aiuta **AFC**, il pulsante sotto **RADE V2**: la ricezione salta una volta di
60 Hz verso il segnale e di solito si aggancia dopo circa due secondi. Se non
riesce entro tre secondi, o quando finisce il passaggio, torna indietro. Il VFO e la frequenza di trasmissione
restano fermi, e lo scostamento mostrato è quello reale. Il corrispondente La
sente quindi ancora spostata di quel valore, finché uno dei due non corregge la
sintonia. Senza AFC, giri il VFO nella direzione indicata finché RADE si
aggancia. Da circa 94 Hz di scostamento V2
può agganciarsi a una portante sbagliata, e la voce diventa incomprensibile. Su
QO-100 la correzione con il beacon tiene di solito lo scostamento molto al di
sotto.

RADE V2 trasmette, oltre alla voce, anche il nominativo, come FreeDV 3.0.
StyXmtr invia il nominativo impostato in *Impostazioni > Radio* o, se
manca, quello registrato. Un nominativo cambiato vale dalla prossima
connessione con il Pluto. Fino a otto caratteri stanno in un ciclo di circa
4,5 s; quelli più lunghi, come VE3/KG6AOV/MM, ne richiedono due. Un nominativo
ricevuto compare in un elenco nella sezione FreeDV, con l'ora (UTC) e la
frequenza della stazione corrispondente, come in Transcription. La riga più
recente sta in fondo, e **Clear** svuota l'elenco. Una nuova riga nasce con un
altro nominativo o un nuovo passaggio. Inoltre il nominativo resta per 30
secondi sopra lo spettro, sulla frequenza della stazione corrispondente, come
con QTOC. Un clic sintonizza lì. RADE V1 non trasmette il nominativo.

Su QO-100, RADE e RADE V2 la portano sulla frequenza di chiamata
10489,640 MHz, sul VFO A e senza split. Se in RADE lascia il segmento DIGI del
piano di banda (da 10489,580 a 10489,650 MHz), il modo torna in USB. In
*Impostazioni > Radio* può consentire FreeDV su tutto il transponder NB. Sopra la
cascata, la striscia degli spot mostra il segno **FreeDV**. Un clic su di esso
sintonizza 10489,640 MHz e all'inizio attiva RADE V2. Può nascondere il segno in
*Impostazioni > Etichette freq.* Se ha deselezionato RADE e RADE V2 in
*Impostazioni > Aspetto*, spariscono la sezione FreeDV e il suo pulsante. Il
segno allora sintonizza soltanto.


### 7.7 Sezione Recording

Recording c'è in entrambi i layout. La sezione ha due righe: sopra l'audio,
sotto I/Q.

**● Record** registra la ricezione così come arriva. La
registrazione parte subito, un secondo clic la termina. Finché è in corso, il
pulsante mostra da quanto tempo. Il file prende il nome da data e ora in UTC e
dalla frequenza in kHz, per esempio `20261125_143012UTC_10489750kHz.wav`.
StyXmtr non ne alza il livello, e il volume agisce solo sull'altoparlante: al
10 % la registrazione è forte quanto al 100 %.

Mentre trasmette, Record registra anche il suo microfono, così come esce:
dopo Mic NR, equalizzatore, guadagno e Mic Mute. Anche il voice keyer e Play
finiscono nel file. Ricezione e microfono sono mescolati in un'unica traccia.
Via QO-100 si sentirà quindi due volte, direttamente e circa un quarto di
secondo dopo dal satellite. Nei modi dati Record registra solo la ricezione, e
la registrazione I/Q non contiene mai il microfono.

**▶ Play** trasmette subito l'ultima registrazione. Con **File …** sceglie
invece un altro file WAV o MP3, che Play poi trasmette. Durante la
riproduzione il pulsante mostra quanto manca. Un secondo clic, il PTT o il VOX
la interrompono.

La riproduzione fa la stessa strada del Voice-Keyer. Il PTT si attiva e il
file prende il posto del microfono. Passa per l'equalizzatore, Mic Mute e le
impostazioni di Trasmissione. Solo +20 dB e il guadagno del microfono non
valgono, perché il file è già a pieno livello. In USB-D, LSB-D, CW-D e CW-R-D
Recording non trasmette, né mentre trasmette il Voice-Keyer.

Cartella e formato si stabiliscono in *Impostazioni > Audio* (paragrafo 10).
Senza altra scelta, le registrazioni stanno nella cartella `StyXmtr/Aufnahmen`
della sua cartella utente. StyXmtr salva l'MP3 a 64 kbit/s mono.

**La riga I/Q.** Sotto, StyXmtr può registrare l'intero spettro che il Pluto
campiona, non solo l'audio. Più tardi lo riproduce come se fosse dal vivo.
Così funziona anche Data (IQ) Recording in SDR Console.

**● IQ Record** avvia la registrazione, un secondo clic la ferma. Accanto
vede la dimensione e il numero di parti. Il file va nella stessa cartella
delle registrazioni audio e prende il nome da data, ora UTC e centro dello
spettro, per esempio `20261125_143012UTC_10489750kHz_IQ.wav`. Ha due canali, I
e Q, e oltre 4 GB diventa RF64. A 1,344 MS/s, con 16 bit servono circa 19 GB
all'ora. Con la divisione, i file si chiamano `_001`, `_002` e così via. Se il
disco non tiene il passo, la riga segnala blocchi persi.

**▶ IQ Play** riproduce l'ultima registrazione I/Q, **IQ File …** ne sceglie
un'altra. Il file prende allora il posto del Pluto. Cascata, demodulazione,
filtri e S-meter funzionano come dal vivo, e può sintonizzarsi liberamente
all'interno della registrazione. IQ Play unisce da solo le registrazioni
divise. Il pulsante mostra il tempo rimanente. Alla fine, o dopo un secondo
clic, StyXmtr torna al Pluto, sulla frequenza di prima.

Ci sono alcuni limiti. IQ Play ha bisogno del Pluto collegato, perché dà il
ritmo, e la registrazione deve avere la stessa frequenza di campionamento.
Durante la riproduzione StyXmtr non trasmette e non registra nulla di nuovo. Se
il rig gira su un altro computer in rete, come il Pi vicino alla parabola, la riga I/Q
non c'è. StyXmtr riproduce anche altri file WAV con I e Q se la frequenza
centrale è nel nome, per esempio `10489.550MHz` o `10489550kHz`.

### 7.8 Sezione HamDRM: trasmettere e ricevere immagini e file

HamDRM è SSTV digitale, come la usano EasyPal e QSSTV. L'immagine arriva o
esattamente come è stata trasmessa, o con dei buchi che può richiedere di nuovo.
Non c'è rumore nell'immagine come nella SSTV analogica. La sezione ha tre
colonne: Trasmettere con, Da trasmettere e Immagine attuale. Anche
piccoli file possono viaggiare così.

**Nota:** HamDRM è sperimentale. La trasmissione è provata via QO-100. Un'immagine, un messaggio e un
file sono arrivati completi attraverso un WebSDR. Lo scambio con EasyPal e QSSTV
è provato al computer. Mancano ancora la ricezione e la richiesta di segmenti con
una seconda stazione via radio.

![La sezione HamDRM. A sinistra le impostazioni per trasmettere, a destra un'immagine in arrivo.](images/it/hamdrm.png)

**Ricevere.** Imposti USB-D. Nel segmento digitale di QO-100 lo fa per lei *Mode Follow
Bandplan* (sezione 5.1). Va bene anche USB, ma lì disattivi NR e Auto notch, entrambi
danneggiano il segnale. **REQ Auto** trasmette solo in USB-D e LSB-D. **Receive** avvia la ricerca. StyXmtr riconosce da solo modo, QAM e
larghezza. A destra dell'immagine una barra mostra ogni segmento già arrivato.
Nominativo, nome del file e dati del segnale stanno nello stesso riquadro
dell'immagine, alla sua destra. Se
l'altra stazione trasmette senza RS, cresce anche l'immagine, prima sfocata, poi
nitida. **Large** la mostra grande in una finestra propria.
Quando è arrivato tutto, lì compare «completo» e la barra è tutta verde. Con RS succede già prima dell'ultimo segmento.

**Folder** passa dall'immagine all'elenco delle immagini e dei file ricevuti. Un clic
su una voce la mostra, un altro su Folder torna indietro senza scegliere. I file
stanno nella cartella `HamDRM`, accanto alle registrazioni (sezione 7.7). Un doppio
clic sull'immagine la apre. StyXmtr compone il nome del file con ora,
frequenza e nominativo. Ciò che non è né un'immagine né un
file ammesso viene scartato. Mentre
trasmette, la ricezione si ferma. Receive è acceso dopo l'installazione: l'attesa
richiede pochissimo calcolo, e così non perde nessuna trasmissione. Se lo spegne, resta spento anche al prossimo avvio del
programma. Anche il **Preset** per computer poco potenti lo spegne.

**Trasmettere.** **Add …** mette immagini nell'elenco; vanno in onda quelle
spuntate. Entrambi gli elenchi mostrano una piccola anteprima di ogni immagine, per
i file l'estensione. StyXmtr prima riduce le immagini e mostra la durata nel pulsante **Send**. Send
le trasmette una dopo l'altra, **Stop** interrompe subito. Ciò che è stato trasmesso
perde la spunta, e il prossimo Send non lo ripete. Se imposta un tempo in
**Repeat**, le spunte restano e il giro ricomincia dopo quel tempo, finché non preme
Stop. Di fabbrica Repeat è su «Spento». Se Receive è
acceso e sta arrivando un'immagine, aspetta che finisca.

Durante la trasmissione, a destra nel riquadro dell'elenco c'è una barra rossa. All'inizio è
piena e si svuota finché tutto è partito. Accanto legge quanto c'è da trasmettere,
quanto è già partito, quanto dura la trasmissione e quanto manca.

Per trasmettere StyXmtr ha bisogno del suo nominativo nelle impostazioni. Si
trasmette in USB-D o LSB-D. Con un altro modo **Send** è bloccato e
StyXmtr ne indica sotto il motivo. Microfono e roger beep restano spenti. Se un'immagine dura più di
quanto permette il timer PTT (di fabbrica 5 minuti), StyXmtr blocca la
trasmissione. La frequenza la sceglie lei; StyXmtr non limita HamDRM a una parte
del band plan.

| Scelta | Effetto |
|---|---|
| Mode | A è il più veloce, B regge meglio i percorsi multipli, E meglio di tutti |
| QAM | 4 arriva con più sicurezza e basta da quasi 6 dB di S/N. 16 e 64 sono più veloci, ma richiedono di più: 16 da 11 dB, 64 da 16 dB, sempre in modo A |
| Width | larghezza del segnale, 2,3 o 2,5 kHz |
| RS | protezione dagli errori su tutta l'immagine. RS1 recupera fino al 12 % di segmenti persi, RS2 il 25 %, RS3 il 37 %, RS4 il 50 %. In cambio la trasmissione dura di più |
| Size | lato più lungo dell'immagine, da 320 a 1280 pixel. Le immagini più piccole restano come sono. Con 1280 pixel un'immagine dura a lungo: poco più di sette minuti con 4-QAM, più di quanto permetta il timer PTT di fabbrica, e poco più di tre minuti con 16-QAM, in modo A con RS1 e *Normal* |
| Quality | *High* è più bello e dura di più |

Di fabbrica sono impostati A, 4-QAM e RS1. Un'immagine tipica di 320 pixel
richiede così poco meno di un minuto.

StyXmtr trasmette le immagini piccole sempre senza RS, anche se è selezionato.
Con RS, EasyPal spesso non mostra trasmissioni così brevi. Con RS1 nel modo A il
limite è di circa 3 kB con 4-QAM, 8 kB con 16-QAM e 12 kB con 64-QAM. Se manca
qualcosa, aiuta **Resend**.

Tenga d'occhio il livello. Il segnale ha picchi alti e non sopporta la
saturazione. Se la sezione segnala che interviene l'ALC o il limitatore, abbassi
la potenza. Su QO-100 vale la solita regola: non più forte del faro.

Su QO-100 trasmetta in USB-D. In LSB-D il suo segnale sta sotto la frequenza
impostata, e chi ascolta lì in USB non riceve nulla. Per il modo A con 4-QAM
l'altra stazione ha bisogno di quasi 6 dB di S/N; via radio un'immagine è
arrivata completa con 7 dB. Su QO-100 è meglio usare 4-QAM: per 64-QAM il Suo
segnale dovrebbe essere più forte di oltre 10 dB e supererebbe quasi sempre il faro.

**Leggere la propria trasmissione.** QO-100 è un satellite duplex, quindi può guardare
sé stesso. Spunti **Leggere la propria trasmissione** e attivi Receive. Mentre
trasmette, «Immagine attuale» mostra ciò che torna dal satellite, con segmenti e S/N.
Così regola la potenza: se l'S/N basta appena, aumenti un poco, ma resti sotto il
faro. Non si salva nulla. Se prima c'era un'immagine con dei buchi, dopo la
trasmissione è di nuovo lì. Su altre bande la spunta non ha effetto. L'S/N è quello
della sua stazione; presso l'altra può essere diverso.

**Consiglio.** Dopo una trasmissione letta, StyXmtr sa con che forza lei ritorna da
QO-100 e propone, sotto «Trasmettere con», il modo più veloce che passa ancora con
sicurezza. **Apply** imposta così Mode, QAM e RS. Da solo non cambia nulla.

| S/N | Consiglio |
|---|---|
| sotto 8 dB | A, 4-QAM, RS2, il segnale è debole |
| da 8 a 14 dB | A, 4-QAM, RS1 |
| da 14 a 19 dB | A, 16-QAM, RS1 |
| da 19 dB | A, 64-QAM, RS1 |

Sono compresi 3 dB di riserva. Se cambia la potenza o la banda, la misura non vale più
e StyXmtr ne chiede una nuova. Se l'altra stazione riceve peggio di lei, scenda
piuttosto di un gradino.

**File.** Oltre alle immagini, **Add …** accetta `.txt`, `.adi`, `.csv`, `.gpx` e
`.pdf`. Partono invariati; Size e Quality valgono solo per le immagini. Tenga
d'occhio la durata: già 20 kB richiedono con A e 4-QAM circa un minuto e mezzo.

I file ricevuti compaiono nell'elenco con la loro estensione e stanno nella
cartella `HamDRM/Files`. StyXmtr li salva soltanto e non li apre mai. Un file viene
da una stazione altrui, quindi lo guardi bene prima di aprirlo. EasyPal e QSSTV
accettano tutti e cinque i tipi. EasyPal mostra da sé i testi e può aprire
subito gli altri file con il programma associato.

**Messaggi.** A destra dell'immagine attuale si scrivono brevi testi, per esempio «599,
grazie per l'immagine, 73», fino a 200 caratteri. Se la finestra è troppo stretta, i
messaggi stanno sotto le tre colonne. **Send**, accanto al campo, trasmette il
testo una volta. Anche una frase richiede poco più di
20 secondi, perché il preambolo e l'intestazione durano sempre lo stesso tempo. I
propri messaggi compaiono nell'elenco con il Suo nominativo, in caratteri attenuati. Il più
recente sta in alto e la barra di scorrimento porta ai precedenti. **Stop**, sotto Da trasmettere, interrompe; il
testo resta allora nel campo.

**Trasmettere con Invio.** Se preme Invio nel campo di testo, StyXmtr trasmette il
messaggio solo su una frequenza libera. Libera significa: da 3 secondi non arriva
nessun segnale di questo modo e l'S/N nel filtro è sotto i 3 dB. Se la frequenza è
occupata, il testo resta nel campo e sotto compare un avviso. Così StyXmtr non si
accorge di un segnale molto debole, quindi ascolti anche Lei. **Send** trasmette
sempre subito.

EasyPal mostra i suoi messaggi, e ciò che da lì parte con *Send Text* compare in
StyXmtr. Le lettere accentate arrivano correttamente. Gli alfabeti che EasyPal non
conosce, come il cirillico, li legge solo StyXmtr. I messaggi ricevuti vengono salvati
anche come `.txt` in `HamDRM/Files`. L'elenco è vuoto dopo la chiusura del programma.

**Segmenti mancanti.** Se la sua immagine ha dei buchi, **REQ Missing** li
chiede alla stazione che trasmette. Per farlo StyXmtr va brevemente in onda. Finché non arriva il rinvio, immagine e barra
restano con i buchi. Viceversa, **Resend** compare quando
un'altra stazione ha bisogno di segmenti di una sua immagine, con nominativo,
numero e durata sotto. Se chiedono più stazioni, StyXmtr riunisce le richieste
e un solo rinvio serve a tutte. Senza la casella
**REQ Ack Auto** StyXmtr non rinvia mai nulla da solo.

**Più immagini con buchi.** Se una stazione manda più immagini di seguito, aspetti la
fine della serie e poi faccia clic una volta su **REQ Missing**. StyXmtr chiede una dopo
l'altra tutte le immagini con buchi, ciascuna una volta, cominciando dall'ultima
sentita. Funziona anche se l'ultima immagine è completa. Accanto al pulsante si vede
quante ne restano. Prima di ogni nuova richiesta StyXmtr aspetta il rinvio e mostra il
conto alla rovescia; **Stop** lo annulla. Se non arriva risposta, passa all'immagine
successiva dopo circa 20 secondi. Se cambia frequenza o modo, oppure chiude la sezione,
StyXmtr smette di chiedere. Con **REQ Auto** tutto questo avviene senza un clic. StyXmtr
ricorda gli ultimi otto trasferimenti finché Receive resta acceso, e chiede solo
immagini dell'ultima ora sulla stessa frequenza.

**REQ Auto.** Con questa casella StyXmtr chiede i segmenti
mancanti senza un clic. Dopo la fine della trasmissione aspetta da 5 a 8 secondi e
mostra il conto alla rovescia; **Stop** lo annulla. L'attesa cambia un poco ogni
volta, perché più stazioni non trasmettano insieme. Per ogni immagine partono al
massimo due richieste, la seconda non prima di circa 20 secondi se non è arrivato nulla
di nuovo. Se nel frattempo ha cambiato frequenza, StyXmtr non trasmette. Ascolti
comunque la frequenza: lì StyXmtr riconosce solo HamDRM, non un collegamento in SSB.
Attivi la casella solo mentre è alla stazione. A ogni avvio è disattivata.

**REQ Ack Auto.** Con questa casella StyXmtr manda i segmenti richiesti
senza un clic su **Resend**. Aspetta che per 10 secondi nessuno trasmetta in HamDRM,
così tutte le stazioni possono chiedere e un solo rinvio serve a tutte. Il conto alla
rovescia compare sotto **Send**; **Stop** lo annulla. Per ogni immagine StyXmtr
rinvia al massimo tre volte, poi decide Lei con **Resend**. Funziona solo con Receive
acceso e sulla frequenza su cui è partita l'immagine. Anche qui: ascolti la frequenza
e attivi la casella solo mentre è alla stazione. Si disattiva quando chiude la
sezione HamDRM ed è disattivata a ogni avvio.

**Autotest.** Con questo prova REQ e Resend via QO-100 da solo. Spunti un'immagine
nella lista, attivi **Receive**, **Autotest**, **REQ Auto** e **REQ Ack Auto** e
prema **Send**. StyXmtr tratta allora la Sua trasmissione come quella di un'altra
stazione e in ricezione ne scarta un pezzo di proposito. L'immagine parte completa.
Poi chiede il pezzo mancante, sente la propria richiesta via satellite e rimanda il
pezzo. Senza le due caselle fa clic Lei su **REQ Missing** e **Resend**. Con i file
funziona allo stesso modo.

Per questo StyXmtr trasmette fino a tre volte, quindi ascolti prima la frequenza.
Non si salva nulla, nemmeno nella lista delle immagini ricevute. Se StyXmtr sente
un'altra stazione, il test finisce. Funziona solo su QO-100, e la casella si
disattiva quando chiude la sezione e a ogni avvio. Il test non mostra che cosa
succede quando più stazioni chiedono insieme. Il test ha bisogno del duplex: se la
radio è impostata su *Simplex* (sezione 3.1), la casella è bloccata.

**Messaggi nell'autotest.** Se manda un messaggio con l'autotest attivo, compare due
volte nella lista con il Suo nominativo: in caratteri attenuati, come è partito, e in
caratteri normali, come è tornato dal satellite. Qui StyXmtr non inserisce nessuna lacuna.

Si possono rinviare segmenti delle ultime otto immagini dall'avvio del
programma. Lasci Receive acceso finché l'immagine non è completa: spegnendolo si
perdono i segmenti già ricevuti.

### 7.9 Sezione ALT-Modem: più veloce o con meno segnale

ALT sta per **Adaptive LDPC Transfer**. È un modo proprio di StyXmtr per immagini,
piccoli file e messaggi. LDPC è una protezione dagli errori che usa anche la televisione
satellitare: chi trasmette aggiunge tante informazioni in più che il ricevitore ricalcola
da solo le parti disturbate. «Adaptive» vuol dire che lei sceglie tra sei livelli, da
lento e sicuro a veloce. Il vantaggio: con lo stesso segnale un'immagine parte circa due volte
più in fretta che con HamDRM. Oppure arriva ancora dove HamDRM non basta più.

**Nota:** L'ALT-Modem è sperimentale, e anche l'altra stazione ha bisogno di
StyXmtr. EasyPal e QSSTV non lo capiscono. Tre dei sei livelli sono provati via
QO-100. A parità di potenza QPSK arrivava ancora completo quando HamDRM aveva già
dei buchi. La richiesta di parti mancanti e i messaggi vi hanno funzionato
nell'autotest; con una seconda stazione né l'una né gli altri sono ancora provati.

Il procedimento è aperto. Il capitolo 17 descrive con esattezza come è costruito il
segnale, così anche altri programmi possono trasmetterlo e leggerlo.

![La sezione ALT-Modem. È disposta come HamDRM, con solo quattro scelte a sinistra.](images/it/alt_modem.png)

La sezione è disposta come HamDRM (sezione 7.8) e si usa allo stesso modo: **Receive**,
l'elenco da trasmettere, **Folder**, **Large**, **Repeat**, la lettura della propria trasmissione, **Autotest**, **REQ Missing**,
**REQ Auto**, **Resend**, **REQ Ack Auto** e i messaggi. Anche qui: USB o USB-D, NR e
Auto notch spenti, e mai più forte del faro.

**Leggere la propria trasmissione** mostra, mentre trasmette via QO-100, che cosa
torna dal satellite: immagine, segmenti e S/N. Così vede se la sua potenza basta, e
dopo StyXmtr può consigliarle un livello adatto.

**Autotest** serve a esercitarsi quando non c'è un'altra stazione a disposizione. La
sua trasmissione vale allora come quella di un'altra stazione, e di immagini e file
si perde di proposito un pezzo in ricezione. Il pezzo è così grande che nemmeno i
blocchi di riserva lo sostituiscono. Così prova REQ e Resend da solo. Per i
collegamenti normali lasci la casella disattivata. I passaggi sono nella sezione 7.8.

Rispetto a HamDRM cambia solo questo:

* **Mode** sostituisce Mode, QAM e Width e vale solo per la sua trasmissione. In ricezione
  non deve impostare nulla: StyXmtr riconosce il livello da solo. Per questo ogni blocco
  porta con sé un proprio identificativo. L'altra stazione può quindi cambiare livello in
  qualsiasi momento, e lei può anche inserirsi a metà di una trasmissione. I blocchi
  precedenti li richiede poi.
* **Reserve** aggiunge blocchi supplementari alla fine della trasmissione. Un blocco è un
  pezzo dell'immagine e dura da 2 a 9 secondi secondo il livello. Ogni blocco di riserva
  sostituisce un qualsiasi blocco perso per strada, per esempio per un breve disturbo. Così
  un'immagine arriva spesso completa senza che nessuno debba richiedere nulla. All'inizio è
  il 10 %, cioè un blocco per un'immagine di 12; con il 20 % sono due. *off* spegne la
  riserva. I messaggi, le ritrasmissioni e, con il 10 %, le immagini con meno di cinque
  blocchi partono senza riserva.
* L'altra stazione può trovarsi fino a 320 Hz dalla sua frequenza, con HamDRM solo 140 Hz.
  Naturalmente il suo filtro di ricezione deve lasciar passare il segnale. FIL 0 in USB-D
  lo fa.
* La ricezione conta in kB invece che in segmenti. La barra divide il file in parti uguali.
* Durante la trasmissione una barra rossa a destra dell'elenco mostra quanto manca.
  All'inizio è piena e alla fine è vuota. Accanto legge la quantità di dati, quanto è già
  partito, la durata e il tempo rimanente, come nell'immagine qui sotto.
* I messaggi partono in fretta: con QPSK 1/2 una frase breve richiede poco più di
  2 secondi, un testo di 200 caratteri poco più di 4 secondi. Con HamDRM sono circa
  20 secondi.
* Le parti mancanti partono da sole un livello più sicuro dell'immagine. Il livello
  veloce era evidentemente troppo veloce.
* Un'immagine si forma in due passi: presto vede l'intero soggetto, ancora sfocato.
  Poi diventa nitido dall'alto in basso, striscia per striscia, in otto strisce con
  640 × 480 pixel. Se manca una parte, resta sfocata solo la striscia a cui
  appartiene.
* Per questo usa un formato di immagine proprio. Con 640 pixel richiede in media circa la
  metà dei dati di JPEG 2000 con HamDRM. Una versione precedente di StyXmtr non può
  leggere queste immagini, quindi porti entrambe le stazioni alla stessa versione.
* **REQ Auto** aspetta solo da 4 a 7 secondi e **REQ Ack Auto** 9 secondi, perché
  l'ALT-Modem si accorge di un'altra trasmissione prima di HamDRM.
* Ciò che riceve sta nella cartella `ALT-Modem`. StyXmtr salva le immagini nel proprio
  formato come PNG, quelle molto grandi come JPEG, così ogni programma può aprirle.

![Una trasmissione in corso. A destra dell'elenco la barra rossa si svuota, accanto si leggono quantità e tempi.](images/it/alt_modem_tx.png)

| Mode | Consigliato con un S/N | Durata di un'immagine di 640 × 480 pixel, *Normal* |
|---|---|---|
| BPSK 1/2 | sotto 2,3 dB | 1:40 min |
| QPSK 1/2 | da 2,3 dB | 0:50 min |
| QPSK 3/4 | da 5,4 dB | 0:35 min |
| 8PSK 2/3 | da 8 dB | 0:25 min |
| 16APSK 2/3 | da 10,3 dB | 0:20 min |
| 16APSK 3/4 | da 12 dB | 0:20 min |

Le durate sono senza riserva; il 10 % iniziale aggiunge di solito un blocco a un'immagine così. Sono valori medi. Secondo il soggetto ci vuole la metà del tempo o quasi il
doppio. I valori di S/N comprendono 2 dB di riserva. Sotto −0,8 dB nemmeno BPSK 1/2 è sicuro, e
aiuta solo più potenza. All'inizio sono impostati QPSK 1/2, 10 % di riserva, 640 pixel e *Normal*. Se legge la
propria trasmissione via QO-100, StyXmtr propone poi il livello adatto, e **Apply** lo imposta.

**Che cosa significa l'offset in Hz.** Durante la ricezione, accanto a Mode e S/N compare un
valore come *+25 Hz*. L'ALT-Modem trasmette sempre intorno a 1550 Hz nell'audio. Se un
segnale arriva a 1575 Hz, StyXmtr mostra +25 Hz. In USB il segno più significa che l'altra
stazione è più in alto della sua frequenza di ricezione. StyXmtr lo misura sui simboli noti
contenuti in ogni blocco. Il valore si rinnova quindi con ogni blocco letto senza errori e
poi resta fermo.

Contiene tutto ciò che allontana le due stazioni: la frequenza di trasmissione dell'altra
stazione, la sua frequenza di ricezione con il RIT e il resto della deriva dell'LNB che la
correzione con il faro lascia. L'offset non dice quale delle due è fuori frequenza. Non deve
ritoccare nulla: fino a ±320 Hz il ricevitore lo corregge da solo.

Se legge la propria trasmissione via QO-100, l'altra stazione esce dal conto. Con RIT e XIT
spenti e il faro agganciato vede in sostanza il proprio errore di trasmissione. Con **QTOC**
(sezione 7.1) può misurarlo e calibrarlo con precisione.

## 8. QO-100: faro e beacon multimediale

### 8.1 Sezione Sinc. faro

Il LNB della Sua parabola si sposta con la temperatura, a volte di diversi
kHz. Senza rimedio tutte le stazioni deriverebbero lentamente nella cascata.
Per questo StyXmtr, dopo l'apertura, cerca i fari del transponder e segue il
faro centrale. Misura di quanto si discosta dal valore nominale di
10489,750 MHz ed elimina questo scostamento in ricezione, come un navigatore che
verifica di continuo la propria posizione su un faro marittimo.

Oltre alla deriva dell'oscillatore locale (LO) dell'LNB ci sono altri
scostamenti di frequenza che nascono lungo il percorso di trasmissione. StyXmtr
li compensa allo stesso modo:

* **Invecchiamento dell'OCXO nel transponder del satellite:** sposta la frequenza
  di circa -170 Hz (dato di 12/2026) rispetto al valore nominale di 8089,50 MHz.
* **Spostamento Doppler:** il satellite si muove lentamente attorno alla sua
  posizione nominale. Ne risultano circa ±30 Hz, con un periodo di un giorno
  siderale.

*Fonte: Hans J. Hartfuss - DL2MDQ*

A sinistra vede il **Faro centrale** in spettro e cascata. Se la ricerca
sbaglia, faccia clic sul faro. Risulta allora *fissato*, e **Auto** lo libera di
nuovo. StyXmtr lo ricorda separatamente per ogni radio. **Decodifica** apre il
testo del faro (paragrafo 8.2). Al centro, **Scostamento** mostra lo scostamento
misurato negli ultimi 5, 15 o 60 minuti.

A destra c'è lo **Stato**: *in ricerca*, *agganciato* o *perso, mantenuto*.
Sotto seguono scostamento, deriva in Hz al minuto, margine di portante,
qualità e numero di misure. Se *Inseguimento fine* indica «agganciato», un
anello di regolazione tiene inoltre la frequenza in modo ancora più preciso,
come un cruise control che compensa da solo le piccole salite.

La ricerca copre solo ±600 kHz. Se il Suo LNB ha un oscillatore diverso da
9750 MHz, lo inserisca in *Impostazioni > Radio*.

### 8.2 Testo del faro

Il faro centrale trasmette righe di testo in PSK. La finestra le mostra
blocco per blocco con l'ora, lette senza codifica o con correzione degli
errori. Senza faro agganciato non c'è testo.

### 8.3 Sezione Beacon MM

Il beacon multimediale di AMSAT-DL trasmette appena sotto il faro CW
superiore. Porta il DX-cluster, gli spettri di entrambi i transponder e i
bollettini AMSAT. StyXmtr lo legge sempre in parallelo finché il Pluto è su
QO-100, ovunque si trovi il VFO.

La sezione mostra la ricezione (*riceve*, *troppo debole*, *in ricerca*), la
qualità di ricezione nel tempo e i file in arrivo. La qualità si chiama MER.
Pensi a un bersaglio: più i punti ricevuti sono stretti attorno al centro,
più alto è il valore. Sotto circa 11 dB passa solo una parte dei frame. Un
file è completo solo quando sono arrivate tutte le sue parti. Quelle mancanti
arrivano al passaggio successivo.

**DX spots** apre una finestra con gli spot del beacon, il più recente in alto.
Gli spot compaiono anche sopra la cascata. **History** mostra tutti i file
salvati, anche quelli delle sessioni precedenti, e *Show* ne apre uno
singolo. StyXmtr salva i file completi nella cartella `mmbeacon` della
cartella dati.


## 9. Lavorare con altri programmi

### 9.1 WSJT-X e FreeDV

Perché WSJT-X o FreeDV possano comandare StyXmtr, StyXmtr parla il protocollo
di `rigctld` di Hamlib. È una sorta di lingua comune che quasi tutti i
programmi radio capiscono. Attivi l'uscita in *Impostazioni > Interfacce*,
oppure avvii con `--rigctld`. In WSJT-X imposti poi:

* Rig: *Hamlib NET rigctl*, indirizzo `127.0.0.1:4532`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*

L'audio passa per un cavo virtuale (per esempio VB-Cable). È una scheda audio
che esiste solo dentro il computer: ciò che un programma vi suona, l'altro lo
sente. *Impostazioni > Audio* offre per questo un percorso dati proprio:
*Uscita verso il programma dati* e *Ingresso dal programma dati*. Non appena
sceglie USB-D o LSB-D, StyXmtr usa questi cavi al posto di altoparlante e
microfono, e torna indietro quando cambia di nuovo modo. Scelga gli stessi
cavi in WSJT-X.

Se non le serve un cavo, per esempio perché WSJT-X prende l'audio via TCI o
perché usa HamDRM, scelga **nessun cavo**. StyXmtr non apre allora alcuna scheda
audio. Recording, HamDRM, l'ALT-Modem e TCI ricevono comunque l'audio. Con
l'ingresso su *nessun cavo* il tasto PTT resta bloccato, perché non arriverebbe
audio. Via TCI, HamDRM e ALT-Modem può continuare a trasmettere. I dati CW
offrono la stessa scelta (paragrafo 9.6).

L'audio passa invariato: senza +20 dB, equalizzatore, guadagno, Mic Mute,
AF, AF Mute, VOX, compressore e passa-alto. Anche gli altri regolatori di
Set AF 1 e Set AF 2 qui non agiscono. Vale invece un livello fisso: sotto
l'uscita e sotto l'ingresso c'è un campo **Livello** in dB, da −30 a +12 dB,
0 dB di fabbrica. Il livello per WSJT-X si regola quindi lì, non con il
volume.

Perché si veda subito, nei modi dati questi pulsanti e regolatori appaiono
attenuati e bloccati, e così il Voice-Keyer. Le loro impostazioni restano e
valgono di nuovo appena sceglie, per esempio, USB. PWR, ALC e il timer PTT
continuano ad agire. Il paragrafo 9.8 mostra tutto il percorso del segnale in
ricezione e in trasmissione.

Su QO-100 l'audio ricevuto arriva in USB-D e LSB-D 0,15 s più tardi che in USB e
LSB. StyXmtr aspetta questo tempo finché ha la correzione del beacon per quel
preciso momento. Così il tremolio dell'LNB sparisce quasi del tutto, e HamDRM
si riceve con meno S/N. In WSJT-X il valore *DT* sale di circa 0,15 s, il che
non disturba la decodifica.

Passando a USB-D o LSB-D, StyXmtr spegne RIT, XIT e lo squelch (SQL). Dopo può
riaccendere RIT e XIT se le servono.

Se il percorso dati resta su «come l'altoparlante» e «come il
microfono», anche i dati passano per altoparlante e microfono.

WSJT-X manda in trasmissione per la stessa via del PTT. Con `--no-tx` quindi
non può trasmettere nemmeno lui.

**Senza cavo virtuale: TCI.** WSJT-X dalla versione 3 e alcuni altri programmi
parlano anche TCI. Controllo, audio di ricezione e audio di trasmissione passano
in un'unica connessione, quindi non serve un cavo virtuale. Attivi il **Server
TCI** in *Impostazioni > Interfacce* oppure avvii con `--tci`. In WSJT-X imposti:

* Rig: *TCI Client RX1*, indirizzo `127.0.0.1:50001`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*
* attivi *Use TCI Audio* e poi riavvii WSJT-X

La porta si cambia accanto all'interruttore, se la usa già un altro programma.
Il volume, AF Mute e i livelli in *Audio* non agiscono sull'audio via TCI.
Finché un programma trasmette via TCI, il microfono e l'ingresso dati tacciono.
La potenza si regola come sempre con PWR o con il cursore *Pwr* di WSJT-X.

L'audio via TCI ha due livelli propri sotto la porta: **Livello RX** per l'audio
verso il programma e **Livello TX** per l'audio dal programma. Entrambi vanno da
−30 a +12 dB e di fabbrica sono a 0 dB. Agiscono subito e in ogni modo. Con il
livello RX si regola l'indicatore di livello di WSJT-X. Un livello TX più basso
riduce anche la potenza. StyXmtr limita tutto ciò che supera il fondo scala. Un
segnale limitato è distorto, si allarga e disturba i vicini. Alzi quindi il
livello TX oltre 0 dB solo se il programma fornisce un livello troppo basso.
L'avviso accanto ai campi appare allora nel colore di avvertimento.

StyXmtr torna in ricezione quando il programma perde la connessione, quando non
fornisce audio per tre secondi o quando lei preme il pulsante PTT. Il server si
raggiunge solo dallo stesso computer. Non trasporta spot né CW. Perché l'audio
arrivi, StyXmtr deve poter aprire un altoparlante o un'uscita.

**Comandi e letture via TCI.** Un programma può regolare via TCI anche la
larghezza del filtro, il volume, AF Mute, NR, Auto Notch, lo squelch e l'HW AGC, e
accendere TX-Tune. In cambio riceve l'S-meter, la potenza e la frequenza di
trasmissione. Alcuni valori sono diversi da come forse se li aspetta:

* 0 dB di volume nel programma sono il 100 % sul cursore *AF*. Più forte si va
  solo in StyXmtr stesso.
* Con un filtro SSB il programma sposta solo il bordo esterno; quello interno
  resta come nel filtro scelto.
* `AGC_GAIN` in StyXmtr è il **Guadagno RF** da 0 a 70 dB. Agisce solo con *HW AGC
  Off*. Quando l'HW AGC è attivo, il Pluto regola da sé il guadagno e StyXmtr non
  indica alcun valore al programma.
* L'S-meter arriva in dBm, S9 sono −93 dBm. Su QO-100 il beacon vale come S9,
  quindi lì il valore è un confronto con il beacon.
* La potenza è quella all'uscita del Pluto, prima del suo amplificatore, e mostra
  il picco. StyXmtr non misura il ROS e perciò indica 0.
* Su QO-100 StyXmtr indica la frequenza di trasmissione come nel VFO, cioè nel
  downlink.

Quando un programma accende TX-Tune, StyXmtr trasmette il segnale di Tune scelto.
Se la connessione cade, TX-Tune si spegne subito.

**Split via TCI.** Un programma vede entrambi i VFO, può sintonizzarli tutti e due
e accendere o spegnere lo split. Per il programma il canale 0 è sempre il VFO che
lei ascolta e il canale 1 l'altro, anche quando riceve sul VFO B. In WSJT-X
funziona così anche *Split: Rig*; *None* va come prima.

Mentre si trasmette in split, la frequenza di trasmissione resta ferma, anche se
un programma vuole cambiarla. Se un programma ha acceso lo split e si scollega,
StyXmtr lo spegne di nuovo. Lo split acceso da lei resta acceso. Alcuni programmi
però lo spengono quando si collegano, per esempio WSJT-X. Con questo non ascolta
i due VFO insieme. Se il servizio sul bridge è più vecchio, i programmi non
possono accendere lo split.

**Dati I/Q via TCI.** Agli skimmer e ai programmi panoramici non serve l'audio,
ma un'intera porzione della banda. La ricevono come flusso I/Q dalla stessa
porta, e in StyXmtr non c'è altro da attivare. La larghezza della porzione si
imposta nel programma: 48, 96, 192 o 384 kHz. Il transponder a banda stretta è
largo 500 kHz, quindi anche con 384 kHz ne vede solo una parte.

All'inizio la porzione è centrata sulla frequenza di ricezione. Se poi gira il
VFO, la porzione resta ferma. La segue solo quando lei si allontana dal centro di
oltre il 40 % della larghezza impostata, cioè circa 77 kHz con 192 kHz. Se sono
attivi più programmi, conta quello con la porzione più stretta. La correzione
sul beacon vale anche per i dati I/Q. Volume, filtri, riduzione del rumore e i
livelli per TCI non agiscono su di essi.

Se StyXmtr lavora in rete, i dati I/Q arrivano dal servizio. Con 384 kHz sono
poco più di 12 Mbit/s aggiuntivi; via WLAN scelga meglio una larghezza minore. Il
servizio deve essere recente quanto il programma: uno più vecchio non fornisce
I/Q.

### 9.2 LogRunner sullo stesso Pluto

In *Impostazioni > Interfacce* attivi **Condividi l'apparato con
LogRunner**. StyXmtr apre allora la sua porta 52100. Nel controllo TRX di
LogRunner scelga il Pluto, «PlutoTRX gira» in rete, l'indirizzo
`127.0.0.1:52100` e la chiave che StyXmtr mostra accanto.

Entrambi vedono allora la stessa cascata e sentono la stessa ricezione. Il
PTT appartiene a chi ha trasmesso per ultimo. Chi rilascia o chiude il
collegamento non toglie nulla all'altro. Se LogRunner se ne va, StyXmtr
continua a funzionare.


### 9.3 Superfici di controllo e programmi propri

La stessa uscita rigctld raggiunge quasi tutto ciò che StyXmtr offre come
cursore, scelta o pulsante. È pensata per superfici di controllo come la
Logitech MX Creative Console o un Loupedeck, ma anche per i vostri script.

Dove Hamlib conosce un nome, StyXmtr usa quel nome con le unità di Hamlib.
`L AF 0.5` porta il volume a metà del cursore, cioè al 100 %. `U ANF 1` attiva
l'auto-notch. Ne approfittano anche gli altri programmi che parlano Hamlib.
Ciò che Hamlib non conosce ha un nome proprio e usa le unità della finestra:
`L FILTER_WIDTH 1800` imposta la larghezza del filtro a 1800 Hz,
`L SCOPE_SPAN s25` l'ampiezza a ±25 kHz e `L SCOPE_ZOOM 4x` lo zoom in modo
FIX a quattro volte.

I comandi principali:

* `L`/`l` per livelli e scelte, `U`/`u` per gli interruttori. `l ?` e `U ?`
  elencano i nomi.
* `J`/`j` e `Z`/`z` per lo scostamento RIT e XIT, `N`/`n` per il passo di
  sintonia.
* `V VFOA` o `V VFOB`, `S 1` per lo split, `G` per A = B, A ⇄ B, cambio di
  banda e un passo su o giù.
* `E 3` e poi `G TO_VFO` richiama il tasto di memoria 3, `G MEM_STORE` vi
  salva frequenza e modo. `\get_memories` indica quali tasti sono occupati.
* `\send_voice_mem 2` riproduce M2 del voice keyer, `\stop_voice_mem` lo
  ferma, `\rec_voice_mem 2` registra.
* `\set_ptt_lease 1000` attiva un uomo morto per questa connessione: chi ha
  trasmesso deve farsi vivo con `\ptt_alive`, altrimenti StyXmtr rilascia dopo
  un secondo. Così un tasto PTT sulla superficie non resta bloccato.
* `\dump_controls` restituisce l'elenco completo con gli intervalli di valori.
  Una superficie di controllo può ricavarne i propri tasti.

Tutti i nomi, le unità e gli intervalli sono in `docs/RIGCTLD.md`.

La trasmissione resta legata allo stesso blocco del PTT. Con `--no-tx`
StyXmtr rifiuta anche la potenza, il TX tune e la riproduzione del voice
keyer. A differenza del PTT, il TX tune e il voice keyer continuano quando la
connessione termina. Così uno script può avviare una memoria e disconnettersi
subito. Il TX tune si ferma al più tardi dopo 90 secondi, il voice keyer alla
fine della registrazione. Con *Ripeti* continua finché non lo fermate.


### 9.4 Controller MIDI

Un controller MIDI con encoder, tasti e fader comanda StyXmtr bene quanto il
mouse, e non deve costare molto. StyXmtr accetta qualsiasi controller. Gli
mostri una volta quale comando deve fare cosa, e lui se lo ricorda. Per due
apparecchi diffusi c'è un'assegnazione già pronta.

In *Impostazioni > MIDI* scegli prima l'**Ingresso**. Se l'apparecchio è
collegato, StyXmtr lo apre subito. Se lo colleghi più tardi, StyXmtr se ne
accorge entro mezzo secondo. Accanto, **Ultimo** mostra l'ultimo messaggio
dell'apparecchio, per esempio «CC 1, canale 1, valore 65». Così vedi subito
se il controller invia qualcosa, e cosa.

![Impostazioni, pagina MIDI.](images/it/settings_midi.png)

**Apprendere.** In *Nuova assegnazione* scegli una funzione, premi
*Apprendi*, poi muovi il comando o premi il tasto. Gira un encoder di
qualche scatto verso destra. Così StyXmtr capisce come conta. Durante
l'apprendimento non arriva nulla al Pluto, nemmeno da un tasto PTT. Se il
comando era già assegnato, passa alla nuova funzione.

Sotto ci sono tutte le assegnazioni con il loro **tipo**: *Tasto*,
*Regolatore (assoluto)* o encoder. I produttori contano uno scatto
dell'encoder in tre modi. La lista li chiama secondo i valori di uno scatto
a destra e a sinistra: *Encoder 1/127*, *Encoder 65/63* e *Encoder 1/65*. Il
primo e il terzo sembrano uguali girando a destra. Se un encoder va storto
girando a sinistra, cambia qui il tipo. *Rimuovi* cancella
un'assegnazione. Tutto vale subito e resta dopo il riavvio.

**Cosa fanno le funzioni.** La maggior parte corrisponde a un cursore, una
scelta o un pulsante della finestra. Un encoder cambia un livello passo per
passo, un fader su tutta la gamma, e un tasto su una scelta passa alla
successiva. Alcune si comportano come sul dialpad della console Logitech:

* **VFO-DYN** sintonizza 1 Hz per scatto se giri piano, e 10 Hz, 100 Hz o
  1 kHz se giri più in fretta. Se torni indietro o ti fermi un attimo, torna
  subito a 1 Hz. La sottolineatura nel display della frequenza resta su
  1 Hz.
* **VFO (passo proprio)** sintonizza un passo per scatto. Il passo lo scegli
  con *VFO STEP UP* e *VFO STEP DOWN* o con i tasti da *Passo 1 Hz* a
  *Passo 100 MHz*.
* Anche un **comando assoluto sul VFO** funziona, per apparecchi senza
  encoder. Ogni variazione conta allora come uno scatto. Agli estremi però si
  ferma.
* Tenuti premuti, questi **si ripetono**: *Passo su* e *Passo giù* ogni
  0,1 s, il volume a passi del 5 % ogni 0,15 s, *Memoria su* e *giù* e
  *VFO STEP* ogni 0,4 s, *Banda su* e *giù* ogni 0,5 s.
* **Set AF 1** e **Set AF 2** commutano altoparlante e microfono (paragrafo
  4.1). Il tasto del set attivo si accende se l'apparecchio ha i LED.
* **Memoria da 1 a 10**: una pressione breve richiama la memoria. Se tieni
  premuto mezzo secondo, StyXmtr vi salva frequenza, modo, filtro, NR e SQL.
* **Voice keyer da M1 a M8**: una pressione breve riproduce la memoria. Se
  tieni premuto mezzo secondo, parte la registrazione. La pressione
  successiva sullo stesso tasto la termina.
* **MR1 a MR8 on/off**: una pressione breve commuta il ricevitore Memory. Se tieni
  premuto mezzo secondo, salva il VFO, come nella finestra. **MR1 a MR8 audio on/off**
  ne tiene l'audio nell'altoparlante; la pressione successiva lo rilascia. Funziona
  solo finché il ricevitore è acceso. *MR1 > VFO* funziona come il
  pulsante MR > VFO della finestra (sezione 6.4).
* **Roger beep**, **CW ID** e **QTOC-Decode** si accendono e si spengono.
  *Trasmetti QTOC* avvia la misura o la interrompe, *QTOC Apply* applica il valore.
* **PTT (tenere premuto)** trasmette solo finché il tasto è giù, al massimo per quanto permette il timer PTT di fila (di fabbrica 5 minuti, sezione
  10). Se qualcuno stacca il cavo, StyXmtr rilascia subito il PTT. Con
  `--no-tx` StyXmtr non trasmette nemmeno via MIDI.
* **PTT (a ritenuta)** va in trasmissione alla prima pressione e torna in
  ricezione alla seconda, come il pulsante PTT di StyXmtr. Se StyXmtr sta già
  trasmettendo, per esempio da quel pulsante, una pressione torna in
  ricezione. Anche qui vale il timer PTT. Se è su 0, StyXmtr trasmette senza limite di tempo. Se qualcuno stacca il cavo, StyXmtr torna subito in ricezione.

**LED e anelli di LED.** Scegli ancora una volta l'apparecchio in
**Uscita**, e il controller mostra cosa vale. I tasti si accendono per gli
interruttori attivi, il modo in uso, VFO A o B, la memoria in uso, il passo
scelto e il beacon automatico. Voice keyer, tune e PTT si accendono mentre si
trasmette o si registra. Gli anelli di LED e i fader motorizzati seguono il
livello, anche quando lo cambi con il mouse. Un comando che stai girando
viene lasciato in pace per un terzo di secondo. Di fabbrica StyXmtr accende
un LED con il valore 127. Se un apparecchio vuole un altro valore, lo dice il
suo modello. StyXmtr non gestisce i colori.

**Modelli.** In **Modello** scegli un'assegnazione pronta e premi
*Applica*. Sostituisce tutta l'assegnazione precedente. Poi la modifichi come
sempre. Se non c'è ancora nulla di assegnato, StyXmtr sceglie da solo il
modello adatto quando colleghi l'apparecchio, in base al suo nome.

Sono inclusi due modelli. Li abbiamo ricavati dalle impostazioni di fabbrica
dei produttori e non li abbiamo ancora provati su un apparecchio vero. Per
questo il loro nome finisce con «(ungeprüft)», tedesco per «non verificato».

* **Behringer X-Touch Mini**: in modalità standard sul canale 11. I suoi
  encoder inviano di fabbrica valori assoluti. Per sintonizzare, impostali su
  relativo nell'X-Touch Editor e poi cambia il tipo in StyXmtr.
* **Korg nanoKONTROL2**: in modalità CC sul canale 1. I LED seguono StyXmtr
  solo quando nel Korg Kontrol Editor la modalità LED è su *External*.

La tua assegnazione la conservi come modello: scrivi un nome, premi
*Salva*. Diventa un file JSON nella cartella `MIDI` accanto a
`StyXmtr.ini`, cioè `~/StyXmtr/MIDI`. Da lì puoi passarla ad altri. Se un tuo
modello ha il nome di uno incluso, vale il tuo. Il formato del file è
descritto in `docs/RIGCTLD.md`.

Senza controller puoi provare con un cavo MIDI virtuale, come loopMIDI su
Windows o il bus IAC sul Mac, e una tastiera a schermo come VMPK.


### 9.5 Logitech MX Creative Console

Keypad e dialpad della Logitech MX Creative Console comandano StyXmtr in due
modi. Scegli tu quale:

* **Direttamente in StyXmtr**, senza software Logitech. Funziona sul Raspberry
  Pi, su Windows e su macOS. Le assegnazioni si fanno nella pagina *Console*
  delle impostazioni (paragrafo 9.5.1).
* **Tramite Logi Options+ e il plugin di StyXmtr**, su Windows e macOS
  (paragrafo 9.5.2). È la via per Loupedeck CT e Live.

Le due cose insieme non funzionano. Ogni giro della manopola arriverebbe due
volte, una dal plugin e una da StyXmtr.

#### 9.5.1 Direttamente in StyXmtr

Il keypad si collega con il suo cavo USB. Il dialpad lo associ una volta nelle
impostazioni Bluetooth del sistema; poi StyXmtr lo trova da solo. Sul Pi lo
script di installazione prepara i diritti necessari (paragrafo 2.3).

In *Impostazioni > Console* metti la spunta su **Usa la MX Creative Console
direttamente, senza Logi Options+**. Sul Pi è già spuntata, su Windows e macOS
no. Sotto vedi se keypad e dialpad sono collegati e che cosa hai premuto o
ruotato per ultimo.

![Impostazioni, pagina Console.](images/it/settings_console.png)

L'immagine mostra i due dispositivi visti dall'alto, come stanno davanti a te.
I nove tasti display portano le stesse immagini del keypad. Per assegnare:

1. Fai clic nell'immagine su un tasto, sulla manopola grande, sulla rotella o
   su uno dei quattro tasti del dialpad. Oppure premilo o ruotalo sul
   dispositivo: si illumina un attimo di giallo nell'immagine ed è scelto.
   Sotto leggi quale elemento è e che cosa fa in questo momento.
2. Scegli la funzione. Il menu è ordinato per gruppi come *VFO*, *Ricezione*,
   *Trasmissione* o *Modo*. Ogni gruppo si apre verso destra. Per la manopola
   e la rotella offre solo funzioni di rotazione, per i tasti solo funzioni
   da tasto.
3. Premi **Assegna**. Oppure premi **Apprendi** e poi, sul dispositivo, il
   tasto o la manopola che deve ricevere la funzione. Se l'elemento non è
   adatto alla funzione, StyXmtr lo dice e continua ad aspettare.

«– libero –» svuota di nuovo un elemento.

**Pagine**: i tasti display hanno fino a otto pagine. I due tastini in basso a
sinistra del keypad cambiano pagina, come le frecce nell'immagine e l'elenco
**Pagina**. L'ultima pagina dell'elenco è sempre vuota: ciò che vi assegni
diventa una nuova pagina. Il dialpad resta uguale su tutte le pagine.

**Modelli**: *StyXmtr predefinito* è pronto fin dall'inizio. La manopola
grande sintonizza con VFO-DYN, la rotella con il suo passo. I tasti display
portano memorie, NR, A/B, bande e volume; la pagina 2 Modo, Filtro, HW AGC e i
passi fissi. Salva la tua assegnazione con un nome; finisce nella cartella
`StyXmtr/Console`, accanto a `StyXmtr.ini`. **Applica** sostituisce tutta
l'assegnazione con il modello scelto.

I tasti si comportano come con il plugin (paragrafo 9.5.2):

* **Memoria**: una pressione breve richiama, tenere premuto mezzo secondo vi
  salva frequenza, modo, filtro, NR e SQL.
* **Voice keyer M1 a M8**: una pressione breve riproduce, tenere premuto
  registra.
* **RIT e XIT**: una pressione breve commuta, tenere premuto porta lo
  scostamento a 0.
* **MR1 a MR8**: il tasto *on/off* mostra la frequenza e si illumina finché il
  ricevitore Memory è acceso. Tenerlo premuto mezzo secondo salva il VFO. Il tasto *audio on/off* mostra ON o OFF.
* **PTT (tenuto)** trasmette finché il tasto è giù. **PTT (a ritenuta)**
  trasmette alla prima pressione e riceve alla seconda. Entrambi tornano in ricezione al più tardi con il timer PTT (sezione 10).
* Gli interruttori si accendono in arancione finché sono attivi, trasmissione
  e Tune in rosso.

**VFO-DYN** sulla manopola grande sintonizza a passi da 1 Hz a 1 kHz secondo
la velocità di rotazione, come nel plugin: piano 1, 2, 5 o 10 Hz, più veloce
25, 50 e 250 Hz, girando forte 500 Hz e 1 kHz. Quando lasci, il passo torna
gradino per gradino a 1 Hz. Se giri all'indietro vale subito 1 Hz.

**Logi Options+ sullo stesso computer**: finché Options+ è attivo, StyXmtr
lascia stare la console e mostra un avviso nella pagina. Options+ continua a
funzionare in background anche con la finestra chiusa. Hai allora due
possibilità:

* **Ferma Options+**: il pulsante nell'avviso chiude i servizi di Options+, e
  StyXmtr subentra subito. Così si spegne anche il plugin di StyXmtr in
  Options+. Dopo il riavvio del computer Options+ torna attivo e StyXmtr gli
  restituisce la console.
* **Resta con Options+**: togli la spunta e lavora con il plugin come nel
  paragrafo 9.5.2.

#### 9.5.2 Tramite Logi Options+ e il plugin

Con un plugin comandi StyXmtr dal keypad e dal dialpad della Logitech MX
Creative Console, e anche da un Loupedeck CT o Live. Funziona su Windows e
macOS. Sul Raspberry Pi no, perché Logitech lì non offre il suo software. Per
questo lascia senza spunta la casella in *Impostazioni > Console*.

Ti servono tre cose:

1. **Logi Options+** di Logitech. Con questo configuri comunque la console, e
   porta con sé il Logi Plugin Service, che carica i plugin.
2. **Il plugin** `StyXmtr_<versione>.lplug4` dal rilascio di StyXmtr. Un
   doppio clic sul file lo passa a Logi Options+, che lo installa dopo una
   conferma. Un plugin più recente si installa allo stesso modo, sopra il
   vecchio.
3. **L'uscita rigctld** di StyXmtr, in *Impostazioni > Interfacce*. Attraverso
   questa il plugin parla con StyXmtr, sullo stesso computer, su
   `127.0.0.1:4532`.

In Logi Options+ scegli la console e poi il plugin StyXmtr. Le azioni sono in
inglese e raggruppate, per esempio *VFO*, *Receive*, *Transmit*, *Audio*,
*Scope*, *Memory* e *Voice keyer*. Trascinale su tasti e manopole. Se StyXmtr
non è avviato o l'uscita è spenta, i tasti restano grigi e le manopole
mostrano «offline».

**Su una manopola** vanno *VFO*, *VFO-DYN*, i livelli come *Volume*,
*Squelch* o *Power* e le scelte come *Mode*, *Band* o *Filter*. *VFO* e
*VFO-DYN* si comportano come descritto nel paragrafo 9.4: *VFO* con passo
proprio, premendo la manopola cambi il passo, *VFO-DYN* da 1 Hz a 1 kHz
secondo la velocità di rotazione. Su un livello, premere la manopola commuta
l'interruttore corrispondente, per esempio *Volume* il mute audio e *NR level*
la riduzione del rumore.

**Su un tasto** vanno:

* gli interruttori, per esempio *NR (switch)* o *Split (switch)*. Si
  accendono in arancione finché sono attivi, *TX tune* in rosso.
* le scelte con *(next)*, per esempio *Mode (next)*. Ogni pressione prende il
  valore successivo, e il tasto lo mostra.
* pulsanti come *VFO A*, *A = B*, *Band up*, *USB*, *VFO STEP UP* o *Beacon
  auto*. Il modo in uso, il VFO e il passo scelto si accendono.
* **Memory da 1 a 10**: un tasto occupato mostra «M1» e sotto la frequenza,
  come sopra il waterfall. Una pressione breve richiama, tenere premuto mezzo
  secondo vi salva frequenza e modo.
* **Voice keyer da M1 a M8**: una pressione breve riproduce, tenere premuto
  mezzo secondo avvia la registrazione, la pressione successiva la termina.
  Rosso mentre si trasmette o si registra.
* *AF-Set 1* e *AF-Set 2* nel gruppo *Audio* commutano altoparlante e microfono
  e si accendono in arancione finché vale il loro set. Richiedono il plugin
  0.49.
* *AF UP* e *AF DOWN* per il volume a passi del 5 %, *TX Tune sine*,
  *two-tone* e *pulse* per il tune con un segnale fisso (un'altra pressione
  lo ferma).
* **PTT (hold, key)**: trasmette solo finché il tasto è premuto. Se il
  rilascio va perso, StyXmtr rilascia da solo il PTT dopo un secondo senza
  segni di vita, così anche se la connessione cade, e al più tardi dopo 120
  secondi. Questo limite lo porta il plugin stesso. Se il timer PTT della sezione 10 è più breve, vale quello.
* **PTT (latch, key)**: la prima pressione trasmette, la seconda riceve. Se
  StyXmtr sta già trasmettendo, una pressione torna in ricezione. Al posto dei 120 secondi vale il timer PTT (sezione 10). Se il
  plugin o Options+ vengono meno, StyXmtr torna in ricezione dopo un secondo
  senza segni di vita. Serve il plugin 0.32 o successivo.

I tasti tenuti premuti si ripetono come sul controller MIDI: passo su e giù,
volume, memoria su e giù, dimensione del passo e banda.

### 9.6 Programmi CW e decodificatori CW

Se manipola il CW da un programma a parte, come MorseKeyer, o vuole che un
decodificatore legga in parallelo, usi i modi **CW-D** e **CW-R-D**. Si trovano
nell'elenco **Modo** accanto a CW e CW-R.

La ricezione funziona come in CW e CW-R: CW-D ascolta sulla banda laterale
superiore, CW-R-D su quella inferiore. L'audio arriva al programma senza
elaborazione, come in USB-D, quindi senza riduzione del rumore, equalizzatore
né AF Mute. Anche qui un livello fisso sostituisce il volume, con propri campi
**Livello** sotto uscita e ingresso nella parte *Dati CW*, 0 dB di fabbrica.
I regolatori dei set AF non agiscono. Passando a CW-D o CW-R-D, StyXmtr
spegne RIT, XIT e SQL. Dopo può riaccendere RIT e XIT. Il paragrafo 9.8 spiega
che cos'altro cambia.

StyXmtr trasmette il tono fornito dal programma e sposta la frequenza di
trasmissione del pitch CW. Se il programma genera il tono con lo stesso pitch
di StyXmtr, la portante cade esattamente sulla frequenza mostrata. Questo
passa per il normale percorso di trasmissione, perciò il CW funziona anche su
QO-100. Il PTT si comanda come in USB-D, con il pulsante PTT o via rigctld
(paragrafo 9.3). In questi modi il VOX non manipola.

Le schede audio si scelgono in *Impostazioni > Audio*, nella parte *Dati CW*:
*Uscita verso il programma CW* e *Ingresso dal programma CW*. Sono separate dal
percorso dati per USB-D e LSB-D, così WSJT-X e il programma CW hanno ciascuno
il proprio cavo virtuale. Se i campi restano su «come l'altoparlante» e «come
il microfono», CW-D passa per altoparlante e microfono.

Via rigctld StyXmtr segnala CW-D come `CW` e CW-R-D come `CWR`. Se un programma
passa a `CW` via rigctld, StyXmtr va nel CW normale.

Solo per leggere non serve un programma a parte: StyXmtr ha un decodificatore CW
incorporato, veda il paragrafo 5.9.

### 9.7 Log di stazione con Log4OM

StyXmtr non tiene un log di stazione. Se ne occupa un programma di log come
Log4OM 2. Legge frequenza e modo dalla stessa uscita rigctld di WSJT-X. Ogni
QSO che inserisce in Log4OM riceve così frequenza, banda e modo da StyXmtr,
senza dover digitare nulla.

In StyXmtr attivi l'uscita rigctld in *Impostazioni > Interfacce*
(sezione 9.1). In Log4OM proceda così:

1. Apra *Settings > Program configuration > CAT Interface*.
2. Scelga **Hamlib** come interfaccia e spunti **Auto start CAT**.
3. Salvi con *Save and apply*.
4. Apra *Connect > CAT > Show CAT interface*. Scelga **NET rigctl** come
   apparato, inserisca `127.0.0.1:4532` come indirizzo e si colleghi.

Quando in basso in Log4OM si accende la spia CAT verde e in alto compare la
frequenza di StyXmtr, il collegamento funziona. Giri il VFO in StyXmtr e
Log4OM segue.

Log4OM e WSJT-X possono usare l'uscita rigctld contemporaneamente. StyXmtr
serve ogni programma con un proprio collegamento.

Due cose da sapere. L'uscita ascolta solo su questo computer, quindi Log4OM
deve girare sullo stesso PC di StyXmtr. Inoltre Log4OM può avviare un proprio
rigctld per Hamlib. Se questo occupa già la porta 4532, StyXmtr segnala la
porta come occupata, oppure Log4OM non trova l'apparato. In tal caso avvii
StyXmtr con `--rigctld-port 4533` e inserisca `127.0.0.1:4533` in Log4OM.


### 9.8 Che cosa cambia in USB-D, LSB-D, CW-D e CW-R-D

In USB, LSB e CW, StyXmtr prepara l'audio per il Suo orecchio e la Sua voce. A un
decodificatore serve il contrario. Valuta proprio i dettagli fini che una
riduzione del rumore o un compressore modifica. Nei quattro modi con la **D**
StyXmtr toglie quindi di mezzo tutto ciò che serve solo alla voce. Banda laterale
e frequenza sono le stesse di USB, LSB, CW e CW-R.

#### Ricezione: dal Pluto al programma

| Stadio | USB, LSB, CW, CW-R | USB-D, LSB-D | CW-D, CW-R-D |
|---|---|---|---|
| HW AGC del Pluto | come impostato | si spegne al cambio | si spegne al cambio |
| Filtro | come impostato | al cambio FIL 0, da 100 a 3600 Hz | al cambio FIL 0, 500 Hz attorno al pitch CW |
| Correzione del beacon su QO-100 | immediata | allineata nel tempo, l'audio arriva 0,15 s più tardi | immediata |
| Auto notch | in USB e LSB | non agisce | non agisce |
| DSP AGC | come impostato, con Auto medio, in CW con tempi propri | al cambio Auto, lento | al cambio Auto, lento |
| NR | come impostato | non agisce | non agisce |
| Squelch | come impostato | si spegne al cambio | si spegne al cambio |
| Volume | regolatore *AF* | livello fisso *Dati* | livello fisso *Dati CW* |
| AF Mute, RX Mute | agiscono | non agiscono | non agiscono |

**HW AGC:** Con *HW AGC Off* vale il **Guadagno RF** fisso della sezione Ricezione. Così
un segnale forte da qualche parte nella banda non schiaccia tutta la ricezione.
Dietro il filtro resta comunque attivo il **DSP AGC** di StyXmtr.
Mantiene l'audio nel campo che la scheda audio gestisce bene e, dopo un segnale
forte, si prende il suo tempo prima di risalire. Alza o abbassa insieme tutti i
segnali nel filtro, perciò la distanza tra loro resta uguale. Se non vuole
alcun controllo, dopo il cambio lo metta su *DSP AGC Off* (paragrafo 5.5).

**Filtro:** In USB-D e LSB-D è abbastanza largo perché il programma veda in una
volta tutto il campo audio abituale. In CW-D e CW-R-D resta stretto. Con il pitch
CW di fabbrica di 600 Hz il programma sente da 350 a 850 Hz.

**Correzione del beacon:** Il paragrafo 9.1 spiega perché USB-D e LSB-D aspettano
0,15 s. In CW-D e CW-R-D questa attesa non c'è.

**RX Mute:** Su QO-100 il programma riceve l'audio anche mentre Lei trasmette.
Sente quindi il Suo stesso segnale attraverso il satellite. Sulle bande dirette
la ricezione in trasmissione è muta, come sempre.

Ciò che StyXmtr imposta al cambio può modificarlo dopo a mano, per esempio
scegliere un filtro più stretto o accendere l'HW AGC. Quando torna indietro valgono
di nuovo i Suoi valori precedenti di HW AGC, DSP AGC, filtro, NR, Auto notch, squelch e AF.
StyXmtr non ricorda ciò che ha cambiato lì nel modo dati. Se passa soltanto da un
modo D a un altro, tutto resta com'è.

**Via TCI** valgono i due livelli TCI del paragrafo 9.1 al posto dei campi
*Livello*.

#### Trasmissione: dal programma al Pluto

| Stadio | USB, LSB | USB-D, LSB-D, CW-D, CW-R-D |
|---|---|---|
| Sorgente | microfono, Voice-Keyer, Recording | ingresso dal programma |
| Mic NR, +20 dB, equalizzatore, MIC, Mic Mute | come impostato | non agiscono |
| VOX | come impostato | non manda in trasmissione |
| Livello | regolatore *MIC* | livello fisso sotto l'ingresso |
| High-pass, presenza, compressore, clipping | come impostato | spenti |
| Larghezza di banda in trasmissione | *TBW* | sempre da 100 a 2800 Hz |
| ALC e limitatore | agiscono | agiscono |
| Roger beep, CW ID | come impostato | non vengono trasmessi |
| PWR, timer PTT | agiscono | agiscono |

**Larghezza di banda in trasmissione:** In USB-D e LSB-D la ricezione arriva a
3600 Hz, la trasmissione solo a 2800 Hz. Nel programma vede quindi anche segnali
sulla cui frequenza audio non può rispondere. Metta il Suo tono di trasmissione
tra circa 200 e 2700 Hz. Se il corrispondente è più in alto, ritocchi il VFO.

**ALC e limitatore** proteggono il trasmettitore dalla sovramodulazione. Con i
dati dovrebbero avere il meno possibile da fare, perché ogni intervento deforma
il segnale, e un segnale sovramodulato si allarga. Se in trasmissione si muove lo
strumento **ALC**, l'audio è troppo forte. Abbassi allora il livello nel programma
o il campo **Livello** sotto l'ingresso. Anche se l'ALC non si muove, resti un po'
sotto il livello massimo. Tenga presente che un audio più basso riduce anche la
potenza, perché PWR vale per il livello pieno.

**Altri suoni:** Ciò che arriva all'ingresso va in onda. Usi quindi un cavo
virtuale dedicato, altrimenti finiscono in banda anche i suoni di Windows o di un
browser.

#### La frequenza di trasmissione in CW-D e CW-R-D

In USB-D e LSB-D la frequenza mostrata è la portante soppressa. Un tono di 1500 Hz
sta 1500 Hz più in alto in USB-D e 1500 Hz più in basso in LSB-D.

In CW-D e CW-R-D, invece, StyXmtr mostra la frequenza su cui sta la Sua portante.
Per questo sposta ricezione e trasmissione del pitch CW, 600 Hz di fabbrica. Se
anche il Suo programma CW fornisce 600 Hz, tutto coincide. Con 700 Hz è fuori di
100 Hz: sopra la frequenza mostrata in CW-D, sotto in CW-R-D.

Anche qui è il tono che viene trasmesso. In CW sulle bande dirette StyXmtr
manipola da sé una portante, con fronti morbidi e 0,8 s di mantenimento del PTT.
In CW-D e CW-R-D velocità e fronti vengono dal programma, e il PTT lo comanda Lei
o il programma.

#### Se il programma decodifica male

* Se indica troppo o troppo poco livello, ritocchi il campo **Livello** sotto
  l'uscita. Il regolatore *AF* qui non agisce.
* Lì resti possibilmente a 0 dB o meno. Oltre può intervenire un limitatore, che
  mescola i segnali tra loro.
* Se ha stretto il filtro, al programma mancano i segnali al di fuori. Scelga di
  nuovo FIL 0.
* Controlli che riduzione del rumore ed effetti sonori siano spenti anche nel
  programma e nelle impostazioni audio del computer. StyXmtr non può influire su
  di essi.

### 9.9 SSTV analogica con QSSTV

Per le immagini digitali HamDRM è già integrato (sezione 7.8). Le immagini SSTV
analogiche si inviano e si ricevono con un programma a parte, per esempio QSSTV.
Come per WSJT-X, il comando passa per l'uscita rigctld e l'audio per cavi
virtuali. I nomi qui sotto sono quelli di QSSTV-Experimental 10.3.1.

In StyXmtr:

1. Attivi l'uscita rigctld in *Impostazioni > Interfacce*.
2. In *Impostazioni > Audio* scelga un cavo virtuale per *Uscita verso il
   programma dati* e un altro per *Ingresso dal programma dati*. Usi due cavi
   separati, uno per ogni direzione.
3. Scelga il modo **USB-D**, oppure **LSB-D** nei segmenti di banda in LSB.
   StyXmtr usa questi cavi solo nei modi dati.

In QSSTV apra *Options > Configuration*:

1. Nella pagina *CAT* spunti **Enable Hamlib Cat Interface**.
2. Scelga **Hamlib NET rigctl** come *Radio Model*.
3. In *Serial Port/Host* cancelli quello che c'è e scriva `127.0.0.1:4532`, senza
   `http://`. Il campo sembra un elenco a discesa, ma ci si può scrivere. Baud
   rate, parità e handshake qui non contano.
4. Imposti *PTT Control via* su **CAT (Data port)**.
5. Prema **Restart CAT Interface**.
6. Nella pagina *Sound* scelga gli stessi cavi di StyXmtr. L'uscita di StyXmtr è
   l'ingresso di QSSTV e viceversa.

Le voci della pagina *Frequencies* di QSSTV cambiano anche il modo. Vi scelga
`PKTUSB`, che in StyXmtr è USB-D, e `PKTLSB` per LSB-D. Con `USB` StyXmtr lascia
il modo dati e torna al microfono.

#### Se QSSTV non si collega

* **Invalid parameter:** in *Serial Port/Host* c'è ancora una porta seriale, in
  Windows `COM1` di fabbrica, oppure l'indirizzo contiene una barra. Inserisca
  `127.0.0.1:4532`.
* **failed to connect:** l'uscita rigctld è spenta, oppure StyXmtr usa un'altra
  porta.
* QSSTV deve girare sullo stesso computer di StyXmtr. L'uscita non accetta
  collegamenti da altri computer.

### 9.10 Chi ascolta dove: lo StyXmtr-Reporter

Su QO-100 si sente solo chi trasmette. Chi si limita ad ascoltare resta
invisibile. Lo StyXmtr-Reporter cambia le cose: mostra quale stazione ascolta su
quale frequenza del transponder a banda stretta. Così, prima di chiamare CQ,
vede se c'è qualcuno nelle vicinanze. Tutto si trova in *Impostazioni >
StyXmtr-Reporter*.

Segnalare e consultare sono due cose separate. Può usare la lista e le etichette
anche senza segnalare la Sua frequenza. Di fabbrica sono spente entrambe.

#### Segnalare la propria frequenza

Inserisca prima il Suo nominativo in *Radio*. Poi spunti **Segnala la frequenza
di ricezione**. La prima volta un avviso Le dice che cosa diventa pubblico, e
nulla parte finché non preme **Attiva**.

StyXmtr invia una segnalazione poco dopo il collegamento e poi ogni 5 minuti.
Se cambia frequenza o modo, ne segue una nuova, al massimo una al minuto.
Finché gira ancora il VFO, StyXmtr aspetta. Le variazioni sotto i 100 Hz partono
con la successiva segnalazione regolare. Conta solo il ricevitore principale,
non i ricevitori Memory.

La riga sotto la casella indica lo stato, per esempio «Segnalato alle
14:05 UTC». Fuori da 10489,500 a 10490,000 MHz, con il transponder simulato e
durante la riproduzione I/Q, StyXmtr non segnala nulla.

#### Che cosa vedono gli altri

Sono pubblici il Suo nominativo, la frequenza di ricezione, il modo e l'ora
dell'ultima segnalazione. Chiunque può leggerli, in StyXmtr e nel browser su
<https://logrunner.dl1egl.de/StyXmtr-Reporter/>. Tenga presente che un
nominativo porta quasi sempre a nome e indirizzo, e che la lista rivela quando
Lei è in stazione.

Se disattiva la funzione, scollega la radio, lascia il transponder a banda
stretta o chiude StyXmtr, la Sua voce scompare subito. Se in quel momento manca
internet, il server la cancella al più tardi 60 minuti dopo l'ultima
segnalazione. Non c'è uno storico: di ogni nominativo resta solo l'ultima
segnalazione.

I dettagli sono nell'informativa sulla privacy (in inglese):
<https://logrunner.dl1egl.de/en/privacy-policy/>.

#### La lista

**Mostra la lista** chiude le impostazioni e apre una finestra a parte con data,
UTC, frequenza in kHz, nominativo e modo. In alto, con **Segnalazioni degli
ultimi**, sceglie fin dove risale la lista, da 5 a 60 minuti. Un clic su
un'intestazione ordina, un secondo inverte l'ordine. Un doppio clic su una riga
imposta frequenza e modo, ma non durante la trasmissione.

Finché la finestra è aperta, StyXmtr recupera la lista circa una volta al
minuto. In basso è indicato a che ora risale.

#### I nominativi sopra la cascata

Con **Mostra le etichette StyXmtr-Reporter** i nominativi compaiono anche sopra
la cascata, proprio sulla frequenza su cui la stazione ascolta. La finestra non
deve essere aperta, basta che la radio sia collegata. Un clic imposta frequenza
e modo; durante la trasmissione è bloccato.

Se più stazioni ascoltano sulla stessa frequenza, dopo il nominativo c'è il
numero delle altre, per esempio «DL1EGL +3». Passandoci sopra con il mouse,
StyXmtr le elenca con frequenza, modo ed età della segnalazione. Le memorie, le
etichette di frequenza e gli altri contrassegni restano al loro posto. Se lo
spazio non basta, più stazioni si uniscono in un'etichetta, oppure l'etichetta
viene omessa. Nella lista ci sono comunque tutte. Il Suo nominativo non riceve
etichetta.

Ognuno inserisce da sé il proprio nominativo e nessuno lo controlla. Inoltre una
voce significa soltanto che il ricevitore è sintonizzato lì. Se qualcuno sia
davvero davanti all'apparato, il Reporter non lo sa.

#### Il cartello di stato per il proprio sito web

Ha un sito web Suo? Allora può inserirvi un piccolo cartello che mostra se e
dove è in ascolto. Con un punto verde vi si legge per esempio «Listening on 10
489 666 USB» (in ascolto su quella frequenza), con uno grigio «Not listening
right now» (ora non in ascolto). Il cartello esiste solo in inglese. Perché
mostri qualcosa, **Segnala la frequenza di ricezione** deve essere attivo.

Nelle righe seguenti metta il Suo nominativo al posto di DL1EGL, senza aggiunte
come /P. Questo cartello si aggiorna da solo ogni 30 secondi:

```html
<iframe src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL"
  width="340" height="64" style="border:0;border-radius:6px"></iframe>
```

Se il Suo sito non accetta un iframe, usi l'immagine. Cambia solo quando il
visitatore ricarica la pagina:

```html
<a href="https://logrunner.dl1egl.de/StyXmtr-Reporter/"><img
  src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg"
  width="340" height="64" alt="StyXmtr-Reporter: DL1EGL"></a>
```

L'aspetto chiaro o scuro dipende dal dispositivo del visitatore. Se il Suo sito è
sempre scuro o sempre chiaro, fissi l'aspetto nell'indirizzo. Aggiunga
`?theme=dark` (scuro) o `?theme=light` (chiaro), per l'iframe subito dopo il
nominativo e per l'immagine dopo `.svg`:

```text
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL?theme=dark
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg?theme=dark
```

Se disattiva le segnalazioni, il cartello passa a «Not listening right now» al
caricamento successivo. Se le segnalazioni semplicemente non arrivano più, per
esempio perché manca internet, ci vogliono al massimo 11 minuti. Nella lista il
Suo nominativo può allora restare ancora fino a 60 minuti. Il cartello mostra
solo ciò che è già pubblico. Per questo chiunque altro può inserirlo con il Suo
nominativo.

## 10. Impostazioni

*Settings*, a sinistra nella barra di stato accanto a *Connect*, apre una finestra propria.
Con i pulsanti in alto sceglie la pagina. Sono in ordine alfabetico nella
lingua impostata. *Segnalazione errori*, *Registrazione* e *Informazioni* stanno
a parte, in basso a destra nella finestra. Esc chiude la finestra. StyXmtr ricorda dimensioni e posizione.

Se ha scritto qualcosa in un campo senza confermarlo con Invio, StyXmtr lo
chiede alla chiusura. *Applica* salva il valore come Invio, *Scarta* lascia
quello vecchio, *Annulla* lascia aperta la finestra.
Caselle di spunta ed elenchi a discesa valgono subito. Se ne ha cambiato uno
dall'apertura della finestra, StyXmtr chiede anche in questo caso alla
chiusura: *Applica* mantiene la modifica, *Scarta* ripristina lo stato
dell'apertura.

In **Aspetto** sceglie in alto la lingua, che cambia subito, e sotto il tema
(scuro, chiaro o come il sistema). Tutti i numeri seguono la lingua, per esempio se prima dei decimali va una virgola o un punto. Le frequenze nella grande indicazione, sotto il bandscope e nel piè di finestra separano sempre le migliaia con uno spazio. I nomi dei file e i log restano come sono. Sotto il titolo **Bandscope** impostate le **Righe per le segnalazioni DX** sopra la cascata e l'**Altezza del bandscope**.

In **Finestra principale** sceglie un layout. StyXmtr porta con sé tre layout standard: **Layout StyXmtr Def#1** mette tutte le aree una sotto l'altra. **Layout StyXmtr Def#2** e **Layout StyXmtr Def#3** mostrano in alto, sotto la cascata, una visualizzazione e sotto i comandi; altro al paragrafo 4.5. Una nuova installazione parte con Def#2.
Ogni layout ricorda per conto suo **Schermo intero**, **Fila di pannelli 1**, **Fila di pannelli 2**, i due ordini e **Modi nel menu Modo**.
Ciò che impostate lì vale per il layout scelto in quel momento; se cambiate
layout, cambiano anche queste impostazioni.

Oltre ai tre layout standard può crearne di propri. Un layout comprende tutto ciò che imposta nella pagina **Aspetto**; solo **Lingua**, **Tema colori**, le impostazioni di **Vista fine** e le tre regolazioni di **Ricevitori Memory** valgono sempre per tutti. Ne fanno parte anche le colonne di **User-Btn**. I layout standard sono fissi: finché uno di essi è attivo, le impostazioni della pagina sono grigie e una riga in arancione spiega perché. Se clicca comunque su un'impostazione grigia, qui o nella pagina **User-Btn**, si apre un avviso: prima deve creare una copia propria. **Crea copia** La porta direttamente al campo del nome sotto la selezione. Per cambiare qualcosa, scriva un nome sotto la selezione e clicchi **Salva**. StyXmtr crea allora una copia del layout scelto con quel nome e passa a essa. Funziona come i preset dell'equalizzatore. Da quel momento il suo layout conserva subito ogni modifica. Se sceglie un layout nell'elenco, le sue impostazioni valgono subito. **Salva** con il nome di un layout proprio lo sovrascrive, **Elimina** toglie il layout proprio scelto e torna a valere il layout standard della sua forma di base, Def#1 o Def#2. I layout standard non si possono né sovrascrivere né eliminare. All'avvio successivo vale il layout scelto all'uscita.

Quando il puntatore del mouse è sopra il bandscope grande, StyXmtr mostra
accanto la frequenza su cui un clic sintonizzerebbe. In **Frequenza al
puntatore del mouse** scegliete la precisione: 1 Hz, 10 Hz, 100 Hz, 1 kHz,
10 kHz o 100 kHz. Un clic si aggancia poi a quel passo e arrotonda per eccesso
o per difetto al valore più vicino. Con 1 kHz, 10.489.751,600 kHz diventa
10.489.752,000 kHz. **Spento** nasconde l'indicazione e un clic sintonizza
all'hertz, come prima. Di fabbrica: «Attivo, passi di 1 Hz».

L’**Area di stato** sta tra il Bandscope e la grande indicazione di frequenza e mostra a colpo d’occhio cosa è impostato. Nella prima riga ci sono AF-Set 1 e 2, AF Mute, RX Mute, Mic Mute, Mic NR ed EQ, poi banda e modo, quindi filtro, NR, Auto notch, HW AGC e SQL e infine tanti ricevitori Memory quanti impostati in **Ricevitori Memory**. Nella seconda riga seguono Record e IQ Record, poi PTT, VOX, Roger beep e CW ID, quindi QTOC e infine VFO A e VFO B, Split, RIT e XIT con il loro scostamento, Auto-VFO e Auto-RIT. Un punto separa i gruppi. Se la finestra è stretta, una riga va a capo. Ciò che è acceso appare chiaro, ciò che è spento in grigio. Ciò che è muto appare in arancione, una registrazione in corso e PTT in trasmissione in rosso, il decodificatore QTOC in verde. Un ricevitore Memory conta come acceso solo finché è acceso. Se trattiene l’audio, appare in verde. Scelga **Stato**, **Interattivo** o **Spento**. Con **Interattivo**, ogni nome sta in una piccola cornice che diventa blu appena la funzione è accesa. I riquadri si possono cliccare; commutano come il pulsante della funzione. Se una funzione ha più valori, ogni clic passa al successivo e dopo l’ultimo si ricomincia. Questo vale per banda, modo, filtro, HW AGC e SQL. Un ricevitore Memory occupato passa da spento ad acceso, poi all’audio trattenuto e di nuovo a spento. **PTT** trasmette al primo clic e smette al secondo. Ciò che al momento non è possibile non reagisce al clic. Con **Stato** l’area mostra soltanto. L’area di stato fa parte del layout. Nei tre layout standard è spenta; può accenderla in una copia propria. Così il layout abituale non si sposta.

Sotto il titolo **Colonna dei comandi** seguono **Strumenti**, **Indicatori di livello** e **Inerzia degli indicatori**. La sezione 4.2 spiega cosa fanno Strumenti, Indicatori di livello e Inerzia. Poi vengono **Schermo intero**, **Fila di pannelli 1**, **Fila di pannelli 2**, **Ordine della colonna sinistra** e **Ordine della colonna destra**.

**Schermo intero** occupa tutto lo schermo, senza barra del titolo. Con la
casella **StyXmtr si avvia a schermo intero** spuntata, StyXmtr parte così. Il
tasto **F11** lo attiva e disattiva in qualsiasi momento, ma solo per la
sessione in corso. Non cambia la casella. Anche **Esc** esce dallo schermo intero.
Dopo, StyXmtr è sempre nella finestra normale con l'ultima dimensione, anche se prima era ingrandita.
Poiché a schermo intero manca il pulsante di chiusura, compare in basso a destra nella barra di stato il pulsante **Exit**. Chiede conferma prima di
uscire, come **Ctrl+Q** (Cmd+Q sul Mac). Se StyXmtr sta trasmettendo, prima
cade il PTT.

Con **Fila di pannelli 2: Un solo pannello alla volta** i pulsanti da Audio a
Voice-Keyer si comportano come i tasti delle stazioni di una vecchia radio:
premendone uno, il precedente salta fuori. Di questa fila è quindi aperto un
solo pannello alla volta, e un secondo clic sullo stesso pulsante lo chiude.
Vale anche per MIDI e la console. In Def#1 la casella non è spuntata, e
allora se ne possono aprire quanti si vuole. In Def#2 e Def#3 è spuntata. Se la spunta con più pannelli
aperti, resta aperto quello più in alto.

Con **Fila di pannelli 1: Un solo pannello alla volta** vale lo stesso per le visualizzazioni Sinc. faro, Dettaglio, Beacon MM e Grafico S-meter. Senza spunta, tutte le visualizzazioni aperte stanno una sotto l’altra. In Def#1 la casella è senza spunta, in Def#2 e Def#3 spuntata.

In **Modi nel menu Modo** stabilite quali modi offre l'elenco **Modo** nella
barra laterale. I modi deselezionati spariscono solo lì; via MIDI e rigctld
restano disponibili. Il modo attuale resta sempre nell'elenco.

Subito sotto c'è la spunta **Mode Follow Bandplan**. Imposta il modo secondo il band plan
(sezione 5.1) e vale per tutti i layout.

In fondo alla pagina c’è il titolo **Ricevitori Memory**. In **Numero di ricevitori Memory** sceglie quanti ricevitori mostra la colonna sul bordo sinistro, da 1 a 8, sempre a partire da MR1. Il numero fa parte del layout: Def#1 e Def#3 ne mostrano due, Def#2 quattro. In **Cavo audio virtuale** può dare a ogni ricevitore mostrato un cavo proprio verso un altro programma (sezione 6.4). Con due ricevitori nella colonna, anche qui ci sono due campi. Sotto regola in una volta i piccoli bandscope di tutti i ricevitori Memory: **Livello rif.** alza o abbassa la curva (da −40 a +40 dB), **Ampiezza** fissa quanti dB mostra l’altezza (da 20 a 120 dB) e **Ripartizione spettro | cascata** divide l’altezza tra lo spettro in alto e la cascata in basso (dal 15 all’85 %). Di fabbrica valgono 0 dB, 60 dB e 38 | 62 %, come nella vista dettaglio. Questi tre valori non appartengono a nessun layout e si possono cambiare anche in un layout standard.

Le colonne accanto alla cascata sono divise in gruppi. Ogni gruppo ha un titolo con ▾ o ▸: Strumenti, Band/Mode, Ricezione (da Filter a SQL), VFO (dall'inserimento della frequenza ad Auto-RIT), Audio (da AF-Set 1 a Mic Mute) e Transmit (da VOX a PTT). Un clic sul titolo chiude il gruppo o lo riapre, così nasconde ciò che al momento non Le serve. StyXmtr ricorda quali gruppi sono aperti. Nella forma di base di Def#1 anche la Fila di pannelli 1 e la Fila di pannelli 2 ricevono ciascuna un titolo e si possono chiudere.

Con **Ordine della colonna sinistra** e **Ordine della colonna destra** stabilite che cosa sta nelle due colonne accanto alla cascata. Ogni colonna ha sette posti, l'1 in alto. A sinistra stanno fissi i numeri, e accanto a ciascuno scegliete da un elenco: Strumenti, Strumenti RX, Strumenti TX, Strumenti di stato, Band/Mode, Ricezione, VFO, Audio, Transmit, GPO, nella forma di base di Def#1 anche Fila di pannelli 1 e Fila di pannelli 2, e poi Clock Local, Clock UTC, Nominativo e Ricevitori Memory. Con **–** un posto resta libero, e i gruppi sotto salgono.

In una colonna ogni gruppo sta una sola volta. Se scegliete un gruppo che sta già in un altro posto della stessa colonna, i due si scambiano il posto. Lo stesso gruppo può invece stare insieme a sinistra e a destra, per esempio VFO da entrambi i lati. Entrambi mostrano allora la stessa cosa, e un clic sull'intestazione chiude il gruppo da entrambi i lati. I ricevitori Memory esistono una sola volta: se li scegliete in una colonna, lasciano l'altra.

Ogni layout standard porta la sua disposizione. In Def#1 e Def#2 la colonna destra contiene 1 Clock UTC, 2 Strumenti, 3 Band/Mode, 4 Ricezione, 5 VFO, 6 Audio, 7 Transmit. A sinistra Def#1 ha Nominativo, Ricevitori Memory, Fila di pannelli 1 e Fila di pannelli 2, Def#2 Clock Local e i ricevitori Memory. Def#3 distribuisce gli strumenti sui due lati: a sinistra Nominativo, Strumenti RX, Band/Mode, Ricezione e Ricevitori Memory, a destra Strumenti TX, VFO, Audio e Transmit. L'ordine vale per Classica e per Gruppi.

**Strumenti RX** mostra solo AF, Livello, S e S/N, **Strumenti TX** solo ALC, MIC, PO e PTT. Entrambi restano sempre visibili, anche se gli strumenti altrimenti commutano tra ricezione e trasmissione. **Strumenti di stato** mostra Faro, FPGA e RF. Così potete mettere per esempio gli strumenti di trasmissione nella colonna sinistra e quelli di ricezione nella destra.

**Clock UTC** mostra data e ora in UTC al minuto, per esempio «2026-12-13  21:47  UTC». Così nel log non finisce mai un'ora sbagliata. **Clock Local** mostra l'ora locale del computer e indica anche la differenza da UTC, per esempio «13/12/2026  22:47  UTC+1». Potete mettere uno dei due orologi o entrambi, anche uno sotto l'altro. **Nominativo** mostra il vostro nominativo con lo stesso carattere e la stessa grandezza dell'ora: quello inserito in Radio, altrimenti quello della registrazione. Con *Gruppi* tutti e tre hanno come gli altri un'intestazione per chiuderli.

La colonna sinistra si chiude con il tasto **<** a sinistra sopra il Bandscope e si riapre con **>**. Se nella colonna sinistra non c'è nulla, colonna e tasto spariscono.

![Impostazioni, pagina Aspetto.](images/it/settings_display.png)

In **Audio** sceglie un altoparlante e un microfono per **Set AF 1** e **Set AF
2** (paragrafo 4.1). Sotto c'è il percorso dati per USB-D e LSB-D con un livello fisso per uscita e ingresso
(paragrafo 9.1). Se è su «come l'altoparlante» o «come il microfono», segue il set AF
attivo.
A parte, lì sceglie le schede audio e i livelli per CW-D e CW-R-D (paragrafo 9.6).

Se collega o scollega una scheda audio mentre StyXmtr è in funzione, se ne
accorge entro 2 secondi. Non serve riavviare. Gli elenchi di scelta mostrano
subito la nuova situazione, e la barra di stato indica per 8 secondi quale
delle sue schede è stata scollegata o collegata. Se l'altoparlante scelto
scompare, StyXmtr continua sull'uscita predefinita del sistema e ci torna non
appena è di nuovo presente. Il microfono non ha sostituti: finché manca, la
trasmissione resta bloccata fino a quando non è di nuovo collegato. Se lo
scollega durante una trasmissione, StyXmtr rilascia subito il PTT. Tutti gli
altri cambi aspettano la fine della trasmissione.

Sotto, in **Registrazioni (Recording)**, stabilisce la cartella delle
registrazioni e se vengono salvate come WAV o MP3 (paragrafo 7.7). Per l'I/Q
lì sceglie 16 o 32 bit e se StyXmtr divide la registrazione in parti da 1 o
2 GB.

In **Radio** in cima c'è la **radio** in uso con il suo collegamento
(paragrafo 3.1).

![Impostazioni, pagina Radio, con la radio in alto.](images/it/settings_trx.png)

Sotto c'è il gruppo **Pluto**. Raccoglie ciò che StyXmtr imposta nell'apparecchio
stesso, in quest'ordine: correzione del clock, frequenza di campionamento, potenza
massima, modalità 2R2T, calibrare la ricezione e buffer di trasmissione. Sotto c'è
il gruppo **StyXmtr**. Ciò che contiene agisce solo dentro StyXmtr o tramite la
frequenza del LO che StyXmtr dà al Pluto. StyXmtr conserva tutti i valori di
questi due gruppi per ogni radio separatamente.

La **correzione del clock** regola il clock di riferimento del Pluto. Da questo
unico clock il Pluto ricava ricezione, trasmissione e frequenza di
campionamento; se il suo quarzo si scosta, ricezione e trasmissione si
scostano insieme. Inserite la correzione in ppm, da −100 a +100. Su QO-100,
1 ppm vale circa 0,74 kHz in ricezione e 2,4 kHz in trasmissione. Con il Pluto
collegato, il campo mostra ciò che c'è in quel momento nel Pluto, anche se lo
ha scritto un altro programma. La riga sotto mostra lo stesso valore in hertz.
Il Pluto conserva una correzione finché non resta senza alimentazione, cioè
finché non lo staccate dall'USB e dall'alimentatore.

StyXmtr scrive un valore modificato alla prossima connessione. Se il Pluto è
collegato, StyXmtr si ricollega brevemente per questo, mai nel mezzo di una
trasmissione. Con la casella **Beim Verbinden anwenden** (applica alla
connessione), StyXmtr scrive il vostro valore a ogni connessione, anche 0. Così
vale sempre il vostro valore, qualunque programma sia stato usato prima. Se
spuntate la casella mentre il campo mostra un valore del Pluto, StyXmtr adotta
esattamente quel valore. Il Pluto lavora in hertz interi, perciò dopo la
scrittura il campo mostra un valore arrotondato a circa 0,025 ppm.

Se il clock interno si scosta di più di 100 ppm da 40 MHz, StyXmtr non
trasmette, perché la frequenza di trasmissione sarebbe molto lontana. Se il
Pluto è agganciato a un riferimento esterno, per esempio un GPSDO, qui va 0.
Una correzione starerebbe il riferimento preciso, e la riga sotto il campo lo
segnala. La correzione del clock non è la stessa cosa dell'offset RX. L'offset
RX compensa soprattutto lo scostamento dell'LNB e agisce solo dentro StyXmtr;
la correzione del clock agisce nel Pluto stesso. Se usate entrambi, correggete
prima il clock e poi determinate di nuovo l'offset RX.

La **Frequenza di campionamento** stabilisce la velocità con cui campiona il
Pluto, in ricezione e in trasmissione. La cascata ne mostra circa l'80 %. Può
scegliere 0,768 MS/s (parsimoniosa), 1,344 MS/s (standard), 2,304 MS/s (ampia) e
3,072 MS/s (molto ampia). Parsimoniosa alleggerisce un computer debole o un
collegamento lento con il Pluto. Su QO-100 la cascata non mostra più tutto il
transponder, e il LO sta in un vuoto tra i fari invece che sotto. Ampia e molto
ampia mostrano di più di 2 m, 70 cm e delle bande superiori. Richiedono molta
più potenza di calcolo, spesso troppa sul Raspberry Pi. Se vuoto, vale il valore
della configurazione. Una nuova installazione inserisce 0,768 MS/s, perché
questa frequenza arriva completa anche con un collegamento lento. Se il Pluto è
collegato, StyXmtr si ricollega brevemente dopo una modifica, mai nel mezzo di
una trasmissione. Se il collegamento con il Pluto non regge la frequenza scelta,
la barra in basso mostra quanto arriva davvero. L'audio allora si interrompe e
il faro non si aggancia. In tal caso scelga una frequenza più bassa. Nelle
nostre prove un Pluto con un vecchio adattatore di rete USB su una porta da
100 Mbit ha retto solo fino a 1,344 MS/s. Con un adattatore gigabit su una porta
gigabit, a 2,304 MS/s entrambe le direzioni sono arrivate quasi per intero; a
3,072 MS/s passava solo circa l'85 % del flusso di trasmissione. Se il flusso di
trasmissione si interrompe per un attimo, a noi ha aiutato un buffer di
trasmissione più grande (vedi più sotto).

StyXmtr misura allo stesso modo il flusso di trasmissione. Se al Pluto
arrivano troppo pochi campioni di trasmissione, la barra di stato mostra
*Trasmissione: il Pluto riceve solo …*. Il segnale trasmesso allora si
interrompe e si allarga, anche se la ricezione è pulita. Anche qui aiuta una
frequenza più bassa. Per il flusso di trasmissione la barra di stato non mostra
i brevi blocchi. Ogni tanto il Pluto trattiene un blocco di trasmissione per
poco più di 0,2 s. Il buffer di trasmissione lo copre, poi il flusso recupera e
sulla frequenza non manca nulla. Questi blocchi compaiono solo nel registro.
L'avviso appare solo se arrivano troppo pochi campioni di trasmissione per più
di 20 s.

Se è già impostata la frequenza più bassa di 0,768 MS/s, non ce n'è una minore.
La barra di stato dice allora che il computer o il collegamento non ce la fa, e
indica quanto del computer usa StyXmtr in quel momento. Passando sopra con il
mouse compare anche il carico di tutti i programmi insieme. Se il computer è
carico, chiuda altri programmi e imposti il risparmio energetico su prestazioni
elevate; un portatile, collegato alla rete. Altrimenti la causa è il
collegamento: colleghi il Pluto direttamente via USB o tramite una rete più
veloce. Una segnalazione errori (capitolo 15) indica processore, memoria e
carico.

Segue la **Potenza massima**: è ciò che trasmette il Pluto al 100 % di PWR e
di potenza TX-Tune, da −35 a 0 dBm. Se il campo è vuoto, valgono
0 dBm. È il limite che il ramo di trasmissione assume al collegamento e
poi mantiene. Se il Pluto è collegato, StyXmtr si ricollega brevemente dopo una
modifica, mai nel mezzo di una trasmissione. Accanto al campo si legge quale
valore vale in quel momento. Una nuova installazione imposta 0 dBm. Dalla 0.7.1b10 StyXmtr trasmette più forte di prima a parità di potenza massima, di circa 12 dB a 0,768 MS/s e di circa 6 dB a 1,344 MS/s e oltre. Se dopo il Pluto c'è un amplificatore, controlli la potenza prima della prima trasmissione.

La **modalità 2R2T** è pensata per un Pluto con due canali di ricezione e due
di trasmissione; di fabbrica è disattivata. Il firmware del Pluto deve essere
impostato su `2r2t` (`fw_setenv mode 2r2t`, poi riavviare). Con la spunta,
*ANT RX1/RX2* e *ANT TX1/TX2* compaiono nella barra laterale sopra Band e Mode,
e StyXmtr ricorda la scelta per ogni banda (paragrafi 5.5 e 7.2). Senza spunta
non c'è scelta: il Pluto riceve sempre su RX1 e trasmette su TX1, anche se prima
era scelto RX2 o TX2. La scelta memorizzata per banda resta e torna a valere
appena si rimette la spunta. Se il Pluto è collegato, StyXmtr si ricollega per
un attimo.

Sotto c'è **Calibrare la ricezione**. StyXmtr misura per circa mezzo minuto
guadagno e fondo di rumore rispetto al transponder occupato. La parabola deve
essere in posizione e i fari devono essere visibili. StyXmtr interrompe per
questo brevemente un collegamento esistente e lo ripristina dopo. Non
trasmette mai durante l'operazione. Con *Applica la misura* il risultato vale
da subito. Ne dipendono l'indicazione S/N, lo squelch e il limite del
controllo audio. La misura registra anche come il rumore cala verso i bordi
del transponder, che lì è meno sensibile. Così S/N calcola ovunque rispetto al
rumore della frequenza sintonizzata, e un canale libero segna circa 0 dB anche
vicino al bordo. Se avete calibrato l'ultima volta con una versione precedente,
calibrate ancora una volta. La misura vale solo per la frequenza di
campionamento con cui avete calibrato. Il rumore di fondo per hertz si sposta
con i filtri di un'altra frequenza. Se cambiate la frequenza di campionamento,
calibrate quindi di nuovo. Fino ad allora sotto il pulsante compare un avviso
con entrambe le frequenze, e il registro lo segnala alla connessione.
Si misura sempre sul transponder di QO-100. L'Airspy HF+ non lo raggiunge con un
comune LNB, e StyXmtr lo segnala. Con un RTL-SDR la misura vale solo se la chiavetta è
collegata all'LNB della parabola per QO-100.
Funziona anche tramite la StyXmtr-Bridge. In quel caso misura il computer
accanto al Pluto, mentre questo PC conserva i valori e li invia a ogni
connessione. Su entrambi i computer serve almeno la versione 0.8.4b6.

Sotto si trova il **Buffer di trasmissione**, la riserva nel flusso di
trasmissione verso il Pluto, da 60 a 500 ms. Se la rete verso il Pluto si
blocca, ad esempio via Wi-Fi, al Pluto mancano i campioni durante la
trasmissione. Ogni vuoto del genere apre un piccolo buco nel segnale, e il
corrispondente La sente distorto o a scatti. Nel rapporto errori sale allora
`tx_underflows`. In tal caso aumenti il valore, per esempio a 300 ms. Più
riserva significa un po' più di ritardo in trasmissione. Se vuoto, vale il
valore della configurazione. Se il Pluto è collegato, StyXmtr si ricollega
brevemente dopo una modifica, mai nel mezzo di una trasmissione. Una nuova
installazione inserisce 300 ms.

Il gruppo StyXmtr inizia con **Bande e convertitori**, con un convertitore di trasmissione e
uno di ricezione in MHz per banda. Un campo vuoto significa: nessun
convertitore. Per QO-100 qui va l'oscillatore del LNB, come è scritto sul LNB,
di solito 9750, in alcuni 10000 o 10600. Se vuoto, vale il valore della
configurazione. Se il Pluto è collegato, StyXmtr si ricollega brevemente dopo
una modifica, mai nel mezzo di una trasmissione.

Se trasmette su QO-100 con un up-converter, inserisca il suo oscillatore come
convertitore TX. Con ingresso su 70 cm è di solito 1968 MHz, su 2 m 2256 MHz. Il Pluto
trasmette allora su 432 o 144 MHz, e il convertitore porta il segnale a 2400 MHz. Si
sintonizza e si legge sempre il downlink, e i limiti di banda e la protezione del
beacon restano invariati. Se il campo resta vuoto, il Pluto stesso trasmette su
2400 MHz. StyXmtr rifiuta i valori che non portano su 2 m o 70 cm.

Una modifica del convertitore TX lascia la potenza massima com'è. Prima della prima
trasmissione verifichi quindi quanta potenza richiede e sopporta l'ingresso del
convertitore, e imposti la potenza massima di conseguenza. Se il convertitore passa in trasmissione con +12 V sulla
linea IF, questa tensione non deve arrivare al Pluto. La correzione con il beacon
compensa solo la ricezione. Se l'oscillatore del convertitore è spostato, lo corregga
con l'offset TX o con QTOC.

La **Compensazione offset** aiuta le stazioni la cui ricezione o trasmissione è
spostata di un valore fisso, come in SDR Console. L'**Offset RX** e l'**Offset
TX** si inseriscono in Hz, ciascuno con la sua casella, da −100000 a +100000 Hz.
L'offset RX sposta tutto ciò che si riceve: se il beacon appare 500 Hz troppo in
basso, inserisca +500. Demodulatore, spettro, cascata e beacon si spostano
insieme, e su QO-100 resta visibile l'intero transponder. StyXmtr trasmette
spostato dell'offset TX: se il suo segnale arriva 300 Hz troppo in alto,
inserisca −300. L'offset TX vale subito. Per l'offset RX, StyXmtr si ricollega
brevemente se il Pluto è collegato.

Per il segno c'è una regola semplice: riporti lo **Scostamento** che mostra
l'area di sincronizzazione del faro (paragrafo 8.1) con lo stesso segno. Se
mostra −23000 Hz, inserisca −23000. Se il campo contiene già un offset RX, gli
sommi lo scostamento mostrato.

Su QO-100 StyXmtr mette il LO di ricezione 25 kHz sotto il transponder. Così il
picco in continua del Pluto resta fuori dalla banda. Se il LNB deriva durante
l'uso, la banda scivola nella finestra campionata. A 1,344 MS/s restano in alto
solo 12,6 kHz di riserva; oltre non raggiunge più il bordo superiore della
banda. Perciò StyXmtr fa seguire il LO di ricezione da solo. Quando il faro
agganciato mostra per 3 s che in alto o in basso restano meno di 3 kHz di
riserva, StyXmtr reimposta il LO, una volta. Sente una breve interruzione, il
faro resta agganciato e il log riporta il LO vecchio e quello nuovo. Mentre
trasmette, mentre gira QTOC o una registrazione I/Q, StyXmtr aspetta. Il suo
offset RX resta invariato.

Sotto si trova la **Correzione con beacon**, attiva di fabbrica. StyXmtr misura
il beacon e compensa così la deriva dell'LNB in ricezione e nella cascata. Se il
Pluto e l'LNB sono agganciati a un riferimento GPS, non le serve. Senza la
spunta, un aggancio errato del beacon, per esempio per disturbi o un beacon
debole, non può più spostare la frequenza di ricezione. La misura continua:
Beacon sync mostra lo scostamento con la nota «correzione disattivata»,
l'S-meter tiene il beacon come riferimento S9 e il beacon MM continua a
funzionare. La spunta vale subito e solo per la radio scelta. Al posto di
«agganciato» il beacon mostra allora «Correzione disattivata», con un punto
grigio.

Sotto c'è **Livello senza faro**. Su 2 m, 70 cm, 23 cm e 13 cm non c'è un
faro come riferimento. Lì vale S9 = −93 dBm secondo la Raccomandazione R.1
della IARU Regione 1. StyXmtr stima il livello d'ingresso dal guadagno RF e da
un valore nominale del Pluto. Questo valore nominale non è stato misurato, e
ogni Pluto se ne discosta un po'. Se ha un segnale di livello noto, regoli qui
l'indicazione in dB: se StyXmtr mostra troppo poco, aumenti il valore,
altrimenti lo diminuisca. La correzione vale subito, da −30 a +30 dB.

Alla fine della pagina c'è il gruppo **Per tutte le radio**. Ciò che contiene vale
per tutte le radio: computer poco potenti, nominativo, timer PTT, deviazione FM e
FreeDV. La deviazione FM è spiegata nel paragrafo 5.5.

**Computer poco potenti** ha un solo pulsante, **Preset**. È pensato per i
computer che StyXmtr porta al limite, per esempio un vecchio portatile. Un clic
imposta tutto sul carico di calcolo minimo: frequenza di campionamento 0,768 MS/s,
Resolution coarse, tutti i Memory-Receiver spenti, e così anche QTOC-Decode,
Transcription, CW Decoder, HamDRM, ALT-Modem e Mic NR. Mic NR si spegne solo
nell'AF-Set scelto. Il buffer di trasmissione passa a 500 ms. Non fa risparmiare
calcolo, ma dà a un computer lento una riserva contro i vuoti in trasmissione; in
cambio gli altri La sentono un po' più tardi. Poiché la frequenza di campionamento
cambia, StyXmtr si riconnette per un attimo. I Memory-Receiver conservano
frequenza e impostazioni; un clic su MR1 a MR8 li riaccende. Non c'è un pulsante
per tornare indietro. Ciò che vuole riavere, lo reimposti a mano. Il preset non
tocca il modo, per non interferire con un QSO in corso. RADE richiede però potenza
di calcolo aggiuntiva.

**Nominativo** è il suo nominativo, da 3 a 10 caratteri tra lettere, cifre, / e
-. QTOC lo invia nel segnale di misura (sezione 7.1). Se il campo resta vuoto,
StyXmtr prende il nominativo registrato, che compare allora in grigio nel campo.

Segue il **timer PTT**, da 0 a 15 minuti, 5 di fabbrica. StyXmtr trasmette al
massimo per questo tempo di fila, chiunque attivi il PTT: il pulsante, il tasto
**^**, VOX, pedale, MIDI, la console, rigctld o il Tune. Poi torna in
ricezione, e la pressione successiva trasmette di nuovo. La barra **PTT** sotto
gli strumenti mostra il tempo rimanente. Con 0 il timer PTT è spento. StyXmtr
allora non sorveglia più la durata della trasmissione e la responsabilità è
vostra. Una modifica vale subito, senza ricollegarsi al Pluto, anche per una
trasmissione in corso.

In fondo c'è **FreeDV**. Di fabbrica RADE e RADE V2 restano nel segmento DIGI
del band plan, da 10489,580 a 10489,650 MHz. Se il VFO ne esce, StyXmtr passa
in USB. Spunti *FreeDV su tutto il transponder NB* e vale tutto il transponder
a banda stretta da 10489,500 a 10490,000 MHz. Solo fuori diventa USB. Inoltre il passaggio a RADE o RADE V2 non salta più alla
frequenza di chiamata 10489,640 MHz; la frequenza resta.

**Controllo IO** è pensato per i relè USB. StyXmtr ne conosce due tipi: moduli con
chip CH340, per esempio l'LCUS-1, l'LCUS-2 o l'LCUS-4, e schede con un ATtiny45
(TINY45). Può collegare più moduli insieme, anche di tipo diverso. Ogni relè commuta
un amplificatore o un sequencer, segue la connessione al Pluto oppure appartiene a un
pulsante della finestra principale.

Tutti i moduli stanno in una tabella, con una riga per relè. All'apertura della pagina
e con *Cerca*, StyXmtr guarda che cosa è collegato all'USB e la tabella cresce di
conseguenza. Con questo non si attiva nulla: lo fa Lei con la spunta su *Attivo*. Un
CH340, infatti, può trovarsi anche in un keyer CW.

- **Tipo** e **Porta** dicono di quale modulo si tratta: per il CH340 la porta, per
  esempio `COM7`, per il TINY45 il numero di serie di cinque caratteri. Se c'è scritto
  «manca», un modulo attivo al momento non è collegato.
- **Numero** è la quantità di relè sul modulo: 1, 2, 4 o 8. Il TINY45 la comunica da
  sé.
- **Evento** e **Ritardo** si impostano per ogni relè separatamente. Più relè possono
  avere lo stesso evento.

Se un modulo non è nell'elenco perché ha un altro chip, digiti la sua porta sotto la
tabella e faccia clic su *Aggiungi*. Per l'evento può scegliere:

- **PTT**: il relè si chiude per trasmettere. Il ritardo è il tempo dalla chiusura alla
  potenza, da 30 a 2000 ms. Se il Suo amplificatore impiega di più a commutare, imposti
  qui un valore maggiore. Meno di 30 ms non è possibile, il contatto ne ha bisogno.
- **CONNECT**: il relè si chiude appena StyXmtr è connesso al Pluto e si apre alla
  disconnessione. Serve per esempio ad accendere l'alimentazione dell'amplificatore. Il
  ritardo è il tempo dalla connessione alla chiusura, da 0 a 60000 ms.
- Da **GPO 1** a **GPO 8**: il relè segue il pulsante con quel nome. Così commuta per
  esempio un'antenna o accende il preamplificatore. Il ritardo è il tempo dal clic
  all'eccitazione, da 0 a 60000 ms. Allo spegnimento il relè si rilascia subito. Se
  assegna lo stesso GPO a più relè, un pulsante li commuta tutti insieme.

*Prova* chiude i relè di questo modulo per mezzo secondo senza trasmettere. Così
scopre anche quale modulo è su quale porta; per questo la spunta su *Attivo* non
serve. La prova tralascia i relè in uso: quelli CONNECT finché il Pluto è connesso e
quelli di un GPO acceso.

![Impostazioni, pagina Controllo IO.](images/it/settings_ptt.png)

In trasmissione il relè si chiude per primo e la potenza arriva solo dopo il suo
ritardo. Se più relè PTT hanno tempi diversi, anche su moduli diversi, si chiude per
primo quello con il più lungo e la potenza li aspetta tutti. Con 200 e 50 ms il
secondo si chiude 150 ms dopo il primo. Se rilascia il PTT prima, i relè si aprono e
non esce potenza. Al rilascio il Pluto diventa prima muto, poi si aprono tutti i relè
PTT. Così il contatto non commuta mai sotto RF. Il firmware PlutoDVB2 continua a
commutare la propria uscita PTT in base alla potenza. In rete vale un elenco a parte,
vedi il paragrafo seguente. Se cambia qualcosa nei relè, StyXmtr si riconnette e
i relè CONNECT si aprono per un attimo. I GPO accesi si spengono. Se alla connessione
manca un modulo con relè CONNECT, StyXmtr riprova ogni cinque secondi e gli altri
moduli non lo aspettano. Se manca un modulo con relè PTT, StyXmtr non trasmette. Se
StyXmtr si blocca, i relè chiusi restano chiusi finché non scollega il modulo
dall'USB. Il Pluto stesso è allora muto. Su Linux l'utente deve far parte del gruppo
`dialout`; sul Raspberry Pi lo è di fabbrica.

In rete (*Pluto tramite StyXmtr-Bridge*, sezione 3.1) il servizio commuta i
relè del proprio computer, per esempio il Raspberry Pi vicino alla parabola.
La pagina Controllo IO mostra allora un elenco a parte con i moduli di quel
computer. Sta accanto all'elenco di questo PC, ed entrambi restano salvati.
*Cerca* interroga il servizio, quindi bisogna essere collegati. Una porta
inserita a mano va scritta come la chiama il computer del servizio, su Linux
per esempio `/dev/ttyUSB0`. Anche in rete un relè segue PTT, CONNECT o un
pulsante GPO. I pulsanti GPO commutano allora solo i moduli del computer del
servizio, e i moduli di questo PC restano a riposo. Quando la connessione al
servizio termina, lì si rilasciano tutti i relè, anche quelli di un GPO.
*Prova* eccita il relè del servizio per 0,5 s, e per questo il modulo deve
avere *Attivo* spuntato. Tutto ciò funziona solo con la StyXmtr-Bridge; il
servizio di LogRunner non conosce i relè.

I pulsanti dei GPO stanno nel gruppo **GPO**, due per riga. Di fabbrica StyXmtr non lo
mostra. Lo scelga in **Aspetto**, nell'ordine della colonna sinistra o destra, oppure
in **User-Btn** per una delle colonne di quell'area. Entrambe le cose sono possibili
solo in un layout proprio, non nei tre layout standard. Un clic accende, la cornice
blu lo indica, il clic successivo spegne. Un pulsante senza relè resta grigio.

I GPO funzionano anche senza connessione al Pluto e restano accesi quando StyXmtr si
riconnette. All'avvio sono sempre tutti spenti, e quando chiude il programma i loro
relè si rilasciano. Se un relè non si lascia commutare, il pulsante si spegne di nuovo
e la barra di stato in basso ne dice il motivo.

Le schede **TINY45** compaiono sul PC come dispositivo USB «USBRelay1», «USBRelay2»,
«USBRelay4» o «USBRelay8» e non hanno bisogno di una porta seriale. Sanno fare una
cosa che il CH340 non può: segnalano quali relè si sono eccitati. StyXmtr lo controlla
dopo la commutazione. Se un relè PTT resta aperto, la potenza non arriva e StyXmtr
segnala l'errore. Anche *Prova* rilegge lo stato. Su Linux l'utente ha bisogno di
accesso a `/dev/hidraw*`. La regola udev la crea `install.sh`, quindi sul Raspberry Pi
funziona di fabbrica. Se in *Porta* c'è scritto «illeggibile», di solito manca questo
accesso.

Ancora una nota su più CH340 con Linux: nomi come `/dev/ttyUSB0` e `/dev/ttyUSB1`
possono scambiarsi dopo un riavvio. Commuterebbe allora il modulo sbagliato. In tal
caso inserisca sotto la tabella i nomi fissi di `/dev/serial/by-path/` e lasci senza
spunta le righe con `ttyUSB`.

Sotto c'è il **pedale**. Si collega a un adattatore USB-seriale con chip FTDI e
manda in trasmissione come il tasto PTT, anche in rete (RemoteRig). Il PC può
leggere solo gli ingressi CTS, DSR e DCD. RTS e DTR sono uscite e StyXmtr le
tiene entrambe su «attivo». Così il pedale porta con sé la tensione: collega
RTS a CTS (DB9: pin 7 e 8) oppure DTR a DSR (pin 4 e 6). Con un cavo FTDI a
livello TTL il pedale porta semplicemente CTS a massa. Spunti *PTT tramite
pedale* e scelga l'ingresso in *Linea*. *Automatica* prende l'unico adattatore
FTDI collegato; altrimenti scelga o digiti la porta (Windows `COM5`, Linux
`/dev/ttyUSB1`, macOS `/dev/cu.usbserial-…`).

*Tenere premuto* trasmette finché il piede resta sul pedale. *A ritenuta*
alterna trasmissione e ricezione a ogni pressione. In entrambi i casi la trasmissione finisce al più tardi con il timer PTT in *Radio* (di fabbrica 5 minuti). Per
un interruttore normalmente chiuso spunti *Inverti*. La riga sotto mostra in
diretta se il pedale è aperto o premuto, così può verificare il cablaggio senza
Pluto. Se all'avvio o quando collega l'adattatore il piede è già sul pedale,
StyXmtr trasmette solo dopo che lo ha rilasciato una volta. Se scollega
l'adattatore, StyXmtr torna subito in ricezione.

In **Etichette freq.** c'è la tabella delle etichette verdi sopra la cascata. Ogni
riga ha una spunta in **Display**, la **Frequenza** in kHz, **Modo**, **Filtro** e
**NR**, l'**Etichetta**, cioè
la parola breve sopra la cascata, e una **Descrizione** per il testo che appare
sotto il mouse. Può cambiare tutti i valori, anche quelli delle cinque righe
predefinite. **Aggiungi** crea una riga sua, con la frequenza su cui si trova il
VFO. Appena le dà un'etichetta, compare sopra la cascata. Un clic sull'etichetta
imposta anche ciò che sceglie in **Modo**, **Filtro** e **NR**. Con «–»
l'impostazione resta com'è. In USB-D, LSB-D, CW-D, CW-R-D e RADE, StyXmtr regola
da sé filtro e NR e i due campi sono grigi. Il pulsante **Elimina**
toglie una riga. **Predefiniti** ripristina le cinque righe predefinite, le sue
restano. La
tabella vale per tutti i layout.

In **User-Btn** compone l'area dietro il pulsante **User-Btn**. Il pulsante sta nella fila di pannelli 2, tra Tune e Voice-Keyer, e apre un'area con colonne affiancate. In **Numero di colonne** stabilisce quante sono, da una a cinque; di fabbrica tre. Di norma le colonne si dividono la larghezza in parti uguali. Se spunta **I comandi mantengono la loro larghezza standard**, ogni colonna diventa larga quanto la colonna destra, con un ricevitore Memory quanto la sinistra. Le colonne stanno allora al centro, con lo stesso spazio libero a sinistra e a destra. Ogni colonna ha tre posti, uno sotto l'altro. Per ogni posto sceglie uno dei gruppi che possono stare anche nella colonna sinistra o destra, per esempio VFO, Audio o Transmit, oppure un singolo ricevitore Memory. Con **–** un posto resta vuoto e i gruppi sotto salgono. In una colonna ogni gruppo compare una sola volta: se ne sceglie uno che c'è già, i due posti si scambiano. Lo stesso gruppo può invece comparire in più colonne e insieme in una colonna laterale; tutti mostrano la stessa cosa. I ricevitori Memory non compaiono nell'elenco come gruppo intero, ma uno per uno: **Ricevitore Memory MR1**, **MR2** e così via, quanti ne indica **Numero di ricevitori Memory** in Aspetto. Con 4 trova da MR1 a MR4. Un ricevitore mostra nell'area User lo stesso che nella sua colonna e si usa allo stesso modo. Una colonna che nasconde conserva la sua scelta per dopo. Di fabbrica Ricezione, Transmit e Audio stanno affiancati, un gruppo per colonna. Ogni layout conserva la propria scelta e la spunta.

In **Pulsanti del gruppo GPO** dà nomi propri agli otto pulsanti GPO, per esempio «Antenna 2 m». Se lascia vuoto un campo, il pulsante continua a chiamarsi GPO 1, GPO 2 e così via. I nomi valgono per tutti i layout. Quale relè commuta un pulsante si imposta in **Controllo IO**.

In **StyXmtr-Reporter** decide se StyXmtr pubblica in internet la Sua frequenza
di ricezione su QO-100 e se i nominativi delle altre stazioni compaiono sopra la
cascata. Di fabbrica sono spente entrambe le cose. **Mostra la lista** apre la
finestra con tutte le stazioni (sezione 9.10).

In **Interfacce** attiva l'uscita rigctld, il server TCI e la condivisione
con LogRunner, con indirizzo e chiave da ricopiare. **MIDI** configura un controller MIDI
(paragrafo 9.4), **Console** la Logitech MX Creative Console senza Logi
Options+ (paragrafo 9.5.1). **Registrazione** mostra lo stato e il
campo per la chiave.

**Informazioni** mostra versione, cartelle dati e componenti inclusi. Qui
cerca anche una nuova versione e la scarica (sezione 2.4).

**Segnalazione errori** raccoglie tutto ciò che serve all'autore per trovare
un guasto (capitolo 15).


## 11. Registrazione

StyXmtr è gratuito. Una **beta** funziona 90 giorni dalla sua compilazione e
non richiede registrazione. 14 giorni prima della scadenza lo ricorda, e dopo
si avvia solo con l'avviso della nuova versione.

Una **versione completa** funziona 30 giorni senza registrazione. Dopo ha
bisogno di una chiave. Si registra con il Suo nominativo e indirizzo e-mail
sul sito web e riceve una chiave che inizia con `PT1-`. La inserisca nella
finestra iniziale o in *Impostazioni > Registrazione*. Il modo più semplice è
copiarla dalla mail e incollarla nel campo con Ctrl+V o con il tasto destro
del mouse (*Incolla*). StyXmtr toglie da solo spazi e a capo della mail. La chiave non scade, e
StyXmtr la verifica senza internet. Una chiave per LogRunner (`LR1-`) qui non
va bene, StyXmtr ha bisogno della propria.

La registrazione non costa nulla e non La impegna a nulla. La usiamo solo per
sapere chi usa StyXmtr. Lo dice anche la parte alta della pagina
*Registrazione*.

Sotto il pulsante *Registrati (sito web)* si trova la sezione **Sostegno**. Se
StyXmtr Le rende più facile l'attività radio, un caffè virtuale fa sempre
piacere. I pulsanti *Offrire un caffè (Ko-fi)* e *Sostenere via PayPal* aprono
la pagina nel browser, e sotto compaiono entrambi gli indirizzi in chiaro.


## 12. Strumenti

### 12.1 Calibrare dalla riga di comando

`styxmtr-calibrate` esegue la stessa misura di *Calibrare la ricezione*, per
esempio per il Pi vicino alla parabola. Non trasmette mai.

```
styxmtr-calibrate --config <file.json>
```

Senza `--apply` si limita a mostrare. Con `--apply` scrive guadagno e fondo di
rumore nel file indicato. Chiuda prima StyXmtr, perché il Pluto sia libero.

### 12.2 La StyXmtr-Bridge

`styxmtr-service --net` è la StyXmtr-Bridge per il Pi vicino alla
parabola, come nel paragrafo 2.3. Parla lo stesso protocollo di linea del
servizio di LogRunner.


## 13. Riga di comando

| Opzione | Effetto |
|---|---|
| `--config <file>` | configurazione propria al posto di quella di LogRunner |
| `--uri <uri>` | calcolare direttamente su questo apparato |
| `--remote <host[:porta]>` e `--token <t>` | collegarsi a una StyXmtr-Bridge |
| `--no-tx` | bloccare la trasmissione |
| `--rigctld`, `--rigctld-port <n>` | attivare l'uscita rigctld |
| `--tci`, `--tci-port <n>` | attivare il server TCI (porta 50001 o quella indicata) |
| `--share`, `--share-port <n>`, `--share-lan` | condividere con LogRunner; con `--share-lan` anche in rete e non solo sullo stesso PC |
| `--muted`, `--no-audio` | avviare muto, oppure senza audio |
| `--version` | mostrare la versione |
| `--diagnose` | scrivere la segnalazione errori in un file e aprirla, senza interfaccia (capitolo 15) |


## 14. Se qualcosa non funziona

**«libiio nicht gefunden» (libiio non trovata)**: su Windows e sul Mac libiio
fa parte di StyXmtr. Se manca, l'installazione è incompleta: reinstalli
StyXmtr. Sul Pi manca il pacchetto `libiio0`.

**Il Pluto non si apre**: controlli l'indirizzo in *Impostazioni > Radio*. Se LogRunner o un servizio tiene già il Pluto, è occupato.

**Sul Mac StyXmtr non trova il Pluto**: consenta la rete locale in
*Impostazioni di Sistema > Privacy e sicurezza* (paragrafo 2.2).

**«Trasmissione bloccata»**: ha avviato StyXmtr con `--no-tx`.

**Su QO-100 non si possono trasmettere CW, AM o FM**: è voluto, veda il
capitolo 7.
Con un programma CW può trasmettere in CW-D o CW-R-D anche su QO-100
(paragrafo 9.6).

**Non si può scegliere l'unità S, dBm o dBµV**: su QO-100 il faro non è ancora
agganciato. Su una banda diretta la frequenza è sotto 144 MHz, dove non esiste
un riferimento definito per S9.

**HamDRM non trova immagini**: controlli che sia impostato USB e che NR e Auto
notch siano spenti. Se restano dei buchi, aiuta REQ Missing (sezione 7.8).

**«Port … ist auf diesem PC belegt»** o **«Port … nicht frei»** (porta
occupata) per l'uscita rigctld, il server TCI o la condivisione: un altro programma usa già
la porta, per esempio un LogRunner in esecuzione.

**Nessun suono**: controlli in *Impostazioni > Audio* quale altoparlante è
scelto, e se AF Mute è attivo.

**La console resta «non trovato»**: sul Pi forse manca la regola udev.
Esegui di nuovo lo script di installazione. Il dialpad deve essere associato
nelle impostazioni Bluetooth del sistema e impostato sul canale di questo
computer (tasto Easy-Switch). Su Windows e macOS, altrimenti, un avviso dice
che Logi Options+ è attivo (paragrafo 9.5.1).

**Il dialpad non si apre sul Mac**: via Bluetooth il dialpad si presenta
anche come mouse. macOS concede questi dispositivi solo con il permesso
*Monitoraggio dell'input*. StyXmtr lo chiede al primo tentativo. Attiva
StyXmtr in *Impostazioni di Sistema > Privacy e sicurezza > Monitoraggio
dell'input* e riavvia StyXmtr. Dopo ogni aggiornamento macOS lo chiede di
nuovo. Il keypad con cavo USB non ne ha bisogno.

**Il keypad mostra immagini di Logi Options+**: allora Options+ è ancora
attivo e dipinge sopra le immagini di StyXmtr. Fermalo con il pulsante nella
pagina *Console*.

**Interruzioni dell'audio o vuoti nel segnale trasmesso**: la barra di stato
conta i blocchi persi e le interruzioni. Se i numeri salgono, colleghi
computer e Pluto alla rete via cavo invece che via Wi-Fi. Se la barra in
basso indica *Il Pluto fornisce solo …* o *Trasmissione: il Pluto riceve
solo …*, il collegamento non regge la frequenza di campionamento (capitolo 10,
frequenza di campionamento).

Può controllare il percorso verso il Pluto anche senza StyXmtr. Tre cose
tradiscono più spesso un adattatore di rete poco adatto:

- **Velocità del collegamento.** Molti adattatori di rete USB si collegano
  solo a 100 Mbit/s. Nell'uso quotidiano non si nota. StyXmtr
  trasferisce 4 byte per campione in ogni direzione. A 0,768 MS/s sono circa
  3,1 MB/s (25 Mbit/s), a 1,344 MS/s circa 5,4 MB/s (43 Mbit/s), a
  2,304 MS/s circa 9,2 MB/s (74 Mbit/s) e a 3,072 MS/s circa 12,3 MB/s
  (98 Mbit/s). Tanto va verso il Pluto e altrettanto torna indietro, più un
  po' per il protocollo di rete. Il cavo porta le due direzioni separatamente,
  quindi i 100 Mbit/s valgono per ciascuna direzione. Sulla carta basta fino a
  2,304 MS/s, ma non per 3,072 MS/s. Su Windows, PowerShell mostra la velocità di
  ogni adattatore:

  ```
  Get-NetAdapter | Format-Table Name, InterfaceDescription, LinkSpeed
  ```

  Su Linux e sul Pi, `ethtool eth0` (adatti il nome dell'adattatore) mostra
  la riga `Speed`; sul Mac guardi in *Impostazioni di Sistema > Rete >
  Dettagli > Hardware*.

- **Tempo di risposta irregolare.** Un ping di un minuto mostra se i
  pacchetti arrivano in modo regolare. Inserisca l'indirizzo del suo Pluto:

  ```
  ping -n 60 -l 1400 192.168.2.1
  ```

  Sul Mac e su Linux è `ping -c 60 -s 1400 192.168.2.1`. Via cavo i tempi
  restano di solito sotto i 2 ms. Picchi isolati sopra i 20 ms o pacchetti
  persi corrispondono a interruzioni ogni secondo. Con il Wi-Fi tali picchi
  sono normali; per questo il Pluto va collegato via cavo.

- **Risparmio energetico dell'adattatore.** Nelle proprietà dell'adattatore
  (Windows: *Gestione dispositivi > Schede di rete > Proprietà > Avanzate*)
  disattivi *Energy Efficient Ethernet* o *Green Ethernet*. In *Risparmio
  energia* tolga la spunta a «Consenti al computer di spegnere il
  dispositivo». Su Windows rientra qui anche la sospensione selettiva USB
  nelle opzioni risparmio energia. Queste funzioni addormentano l'adattatore
  nelle brevi pause, e il risveglio costa proprio i millisecondi che mancano
  al flusso di trasmissione.

Se niente di tutto questo aiuta, scelga una frequenza di campionamento più
bassa. Con 0,768 MS/s StyXmtr se la cava anche con un collegamento lento.


## 15. Inviare una segnalazione errori

Se nulla nel capitolo 14 aiuta, scriva un'e-mail all'autore. Perché trovi
subito il guasto, StyXmtr prepara tutto il necessario come testo.

Apra *Impostazioni > Segnalazione errori*. StyXmtr compone il rapporto in
pochi secondi: sistema e grafica, connessione e Pluto, audio, MIDI,
interfacce, la configurazione, le sue impostazioni e le ultime 300 righe del
registro. *Copia negli appunti* lo prende, e lei lo incolla nell'e-mail.
Aggiunga in poche frasi che cosa ha fatto e che cosa è successo dopo. Se
preferisce allegare un file, *Salva come file* scrive il rapporto come
`StyXmtr-Diagnose.txt` nella cartella `StyXmtr` della sua cartella utente.

In *Sistema* la segnalazione indica anche su quale computer gira StyXmtr:
processore, core della CPU e thread, memoria e, su Windows, la combinazione per il
risparmio di energia. Aggiunge quanto del computer ha usato StyXmtr: nell'ultimo
minuto, come valore più alto in 5 secondi negli ultimi 10 minuti, e dall'avvio.
Le percentuali contano come in Gestione attività, riferite all'intero computer.
Accanto c'è il carico di tutti i programmi insieme. Se l'audio salta o StyXmtr
segnala che il Pluto fornisce troppo poco, questo mostra se il computer non ce
la fa. Il picco resta visibile anche quando è già tornato in ricezione dopo la
trasmissione.

Chiavi, token e password non compaiono nel rapporto. Il suo nominativo e
l'indirizzo del Pluto sì, perché senza di essi un guasto di connessione è
difficile da seguire. Lei vede tutto il testo prima di inviarlo.

**Se StyXmtr non si avvia affatto**, non arriva alle impostazioni. Per questo
c'è una seconda strada:

- Windows: *StyXmtr Segnalazione errori* nel menu Start
- Raspberry Pi: *StyXmtr Fehlerbericht* nel menu, sotto Hamradio
- Mac: nel Terminale, `/Applications/StyXmtr.app/Contents/MacOS/StyXmtr --diagnose`

Così lo stesso rapporto finisce, senza interfaccia, nel file
`StyXmtr-Diagnose.txt`, che si apre nell'editor di testo. StyXmtr guarda
anche che cosa è collegato via USB e interroga l'ultimo indirizzo del Pluto
usato.

StyXmtr scrive inoltre il suo registro nel file `StyXmtr.log`, nella stessa
cartella. Oltre 1 MB viene messo da parte come `StyXmtr.log.1`.

## 16. Appendice: il procedimento QTOC

QTOC è documentato apertamente. Con le indicazioni di questo capitolo potete
costruire un vostro trasmettitore e ricevitore QTOC che funziona insieme a
StyXmtr. I valori provengono dal codice sorgente (`src/dsp/pskcal.cpp`). Un test
ricalcola i valori di prova in fondo a ogni compilazione.

QTOC è libero. Chiunque può riprodurlo senza chiedere, anche nei propri
programmi. Il codice sorgente di StyXmtr è pubblico su
github.com/DL1EGL/StyXmtr. Accanto a `src/dsp/pskcal.cpp` vi trovate un piccolo
programma di riferimento in Python, `tools/qtoc_reference.py` (sezione 16.8).

### 16.1 Panoramica

| Grandezza | Valore |
|---|---|
| Modulazione | BPSK, spettro espanso a sequenza diretta, un passaggio del codice per simbolo |
| Velocità di chip | 1000 chip/s (durata del chip Tc = 1 ms) |
| Codice di espansione | sequenza m, 31 chip |
| Durata del simbolo (periodo) | 31 ms, circa 32,26 simboli/s |
| Forma dell'impulso | radice di coseno rialzato, roll-off 0,5, ±4 chip |
| Sottoportante | 1500 Hz nel segnale audio |
| Banda occupata | 1500 Hz, da 750 a 2250 Hz sopra la frequenza di trasmissione (USB) |
| Frame | 141 periodi = 4371 chip, con salita e discesa del filtro 4379 chip = 4,379 s |
| Un passaggio | un frame; poi il trasmettitore resta in trasmissione 1 s senza segnale |

StyXmtr trasmette il segnale audio in USB-D, cioè senza equalizzatore
e compressore, sulla frequenza impostata nella parte SSB di QO-100 o nel
segmento per i modi digitali (uplink da 2400,080 a 2400,150 MHz, fino a 2700 Hz
di banda). In LSB-D si trova specchiato sotto. Un ricevitore non deve sapere
nulla del livello né della fase della portante; il procedimento è pensato per
questo.

### 16.2 Il codice di espansione

Il codice è la sequenza m del polinomio x⁵ + x³ + 1, prodotta da un registro a
scorrimento a 5 bit che parte con tutti uni. Ogni passo emette il bit meno
significativo. Un 1 diventa il chip −1, uno 0 il chip +1:

```
state = 0b11111                       # 5 bits
for i in 0..30:
    bit     = state & 1
    chip[i] = -1 if bit else +1
    fb      = (state ^ (state >> 3)) & 1
    state   = (state >> 1) | (fb << 4)
```

Ne risulta (+ per +1, − per −1) `-----++--+-++-++++-+-+---+--+++`.
L'autocorrelazione ciclica vale 31 con spostamento 0 e −1 in tutti gli altri
casi. Ogni periodo del frame inizia con il chip 0.

### 16.3 Il frame

Ogni periodo k porta un segno s[k], +1 o −1. Tutti i 31 chip del periodo vengono
moltiplicati per esso. Il frame ha tre parti:

| Periodi | Parte | Segno |
|---|---|---|
| da 0 a 47 | preambolo | tutti +1 |
| da 48 a 60 | sincronismo | s[k] = s[k−1] · d, con d dal Barker 13 negato: − − − − − + + − − + − + − |
| da 61 a 140 | carico utile, 80 bit | s[k] = s[k−1] · (bit 1 dà −1, bit 0 dà +1) |

Sincronismo e carico utile sono quindi codificati in modo differenziale: un
1 inverte il segno, uno 0 lo mantiene. Così una fase della portante sconosciuta
non disturba. Il preambolo termina con +1, perciò i periodi di sincronismo da
48 a 60 portano `-+-+---+--++-`. Il primo bit del carico utile si riferisce
all'ultimo periodo di sincronismo (−1).

### 16.4 Il carico utile

Gli 80 bit escono con il bit più significativo per primo:

| Bit | Contenuto |
|---|---|
| da 0 a 59 | nominativo, 10 caratteri da 6 bit |
| da 60 a 63 | numero del giro da 0 a 15 |
| da 64 a 79 | CRC-16/CCITT-FALSE sui bit da 0 a 63 |

L'alfabeto: 0 è lo spazio e completa i nominativi corti, da 1 a 26 sono A–Z, da
27 a 36 le cifre da 0 a 9, 37 è «/» e 38 è «-». I valori da 39 a 63 non
compaiono; in quel caso il ricevitore scarta il frame. Prima della trasmissione
il nominativo viene messo in maiuscolo, tutti gli altri caratteri vengono
eliminati e ci si ferma a 10 caratteri. In lettura si tolgono gli spazi finali.

Il numero del giro distingue giri successivi della stessa stazione. StyXmtr lo
incrementa a ogni giro; dopo 15 viene 0.

Per la somma di controllo i bit da 0 a 63 vengono raggruppati in 8 byte, bit più
significativo per primo. CRC-16/CCITT-FALSE significa: polinomio 0x1021, valore
iniziale 0xFFFF, nessuna riflessione dei bit, nessun XOR finale. Anche i 16 bit
seguono con il più significativo per primo.

Un esempio: «DL1EGL» dà i valori di carattere 4, 12, 28, 5, 7, 12 e quattro
volte 0 come riempimento. Con il numero di passaggio 3 e la somma di controllo,
sono gli 80 bit di 16.7.

### 16.5 La forma d'onda

Ogni chip è sagomato con un impulso a radice di coseno rialzato (roll-off 0,5),
troncato a ±4 chip e portato a un picco di 1. Il chip 0 del primo periodo si
trova 4 chip dopo il primo campione. Il segnale in banda base x(t) viene
moltiplicato per un coseno a 1500 Hz la cui fase vale 0 al primo campione:

```
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(t) otherwise  = (sin(pi t (1-b)) + 4 b t cos(pi t (1+b))) / (pi t (1 - (4 b t)^2))
p(t)            = h(t) / h(0)  for |t| <= 4,  else 0        (t in chips, b = 0.5)

x(t)  = sum over i = 0..4370 of  s[i div 31] * chip[i mod 31] * p(t/Tc - 4 - i)
a(t)  = x(t) * cos(2 pi * 1500 Hz * t)                     (Tc = 1 ms, t = 0 at sample 0)
```

Alla fine StyXmtr porta il risultato a un picco di 1. La frequenza di
campionamento è libera. Tune-PWR stabilisce il livello di trasmissione.

### 16.6 Ricevere

Come funzioni un ricevitore è libero. Ecco come fa StyXmtr, ed è facile da
riprodurre:

1. Portare la ricezione (su QO-100 dopo la correzione con il beacon) dalla
   frequenza di trasmissione più 1500 Hz a 0 Hz e decimare a circa 4 kHz. Un
   periodo ha allora 124 campioni.
2. Ricerca grossolana: correlare ciclicamente blocchi di 31 ms con il codice
   (tramite FFT), per ipotesi di frequenza distanti 16 Hz. I moduli sommati su
   48 blocchi danno fase del codice e frequenza.
3. Despreading periodo per periodo a quella fase del codice. Si ottiene un
   valore complesso z[k] per periodo.
4. Decidere in modo differenziale: Re(z[k] · conj(z[k−1])) < 0 significa bit 1.
   Preambolo e parola di sincronismo fissano l'inizio del frame.
5. Frequenza fine: il preambolo dopo il despreading è una portante pura. La sua
   rotazione da un periodo all'altro dà la frequenza con frazioni di hertz.
6. Leggere gli 80 bit del carico utile e controllare la somma di controllo.

QTOC cerca la propria eco su ±5 kHz, QTOC-Decode i frame altrui su ±3 kHz.
Poiché il segnale è espanso, nel waterfall sta circa 17 dB sotto una portante di
pari potenza. La correlazione su tutto il frame recupera questa energia.

I passi 4 e 5 si possono anche scambiare. Il quadrato di z[k] · conj(z[k−1]) non
dipende più dai dati e dà la rotazione prima di ogni decisione. Così fa il
programma di riferimento. È importante perché un residuo di 8 Hz ruota già la
fase di 90° da un periodo al successivo.

Al posto dei dati I/Q va bene anche la BF di un comune ricevitore SSB in USB. Il
frame si trova allora a 1500 Hz nella banda BF, e il passo 1 porta questi 1500
Hz a 0 Hz. Per la frequenza di trasmissione dell'altra stazione sottraete 1500
Hz dal centro del segnale; in LSB aggiungete 1500 Hz. Così QTOC-Decode mette il
suo segno sul VFO dell'altra stazione.

### 16.7 Valori di prova

Con questi valori potete verificare il vostro encoder:

```
code (31 chips)                -----++--+-++-++++-+-+---+--+++
sync, period signs 48..60      -+-+---+--++-
CRC-16/CCITT-FALSE("123456789") 0x29B1
payload "DL1EGL", run 3        10C7051CC00000032C6C
  as bytes                     10 C7 05 1C C0 00 00 03 | CRC 2C 6C
audio "DL1EGL", run 3, 8000 Hz 35032 samples, sum of squares 8505.0258
  samples 4000..4005           -0.778686 -0.327081 0.617219 0.787136 0.000000 -0.696550
```

I campioni sono quelli della BF dopo la normalizzazione a un picco di 1 (sezione
16.5). Verificano in un colpo forma dell'impulso, posizione nel tempo e
sottoportante.

### 16.8 Il programma di riferimento

`tools/qtoc_reference.py` è un piccolo encoder e decoder in Python che richiede
solo numpy. Lo abbiamo scritto basandoci soltanto su questo capitolo, senza
alcuna parte di StyXmtr. Produce campione per campione lo stesso segnale di
StyXmtr, e un test lo verifica a ogni compilazione.

```
python qtoc_reference.py encode DL1EGL 3 qtoc.wav --rate 48000
python qtoc_reference.py decode registrazione.wav
python qtoc_reference.py selftest
```

`encode` scrive un frame in un file WAV. Immesso in un trasmettitore SSB in USB,
è un frame QTOC sulla frequenza impostata. Trasmettete solo negli intervalli di
16.1.

`decode` legge la BF di un ricevitore SSB in USB: un file WAV mono a qualsiasi
frequenza di campionamento, lungo almeno 4,6 s e con dentro il frame intero.
Stampa nominativo, numero di passaggio, l'inizio del frame e lo scarto della
sottoportante da 1500 Hz. Cerca su ±600 Hz (`--search` lo cambia) e legge frame
a partire da circa 25 dB-Hz di C/N0.

`selftest` verifica i valori di 16.7 e legge un frame rumoroso.

## 17. Appendice: l'ALT-Modem

L'ALT-Modem (Adaptive LDPC Transfer, sezione 7.9) è documentato apertamente. Con le
indicazioni di questo capitolo potete costruire un vostro trasmettitore e ricevitore
che funziona insieme a StyXmtr. I valori provengono dal codice sorgente
(`src/dsp/datalink*.cpp`, per il formato di immagine `src/app/strip_picture.cpp`,
per la risposta automatica `src/app/file_modem.cpp`). Un test ricalcola i valori di
prova di 17.9 a ogni compilazione.

Il procedimento è libero. Chiunque può riprodurlo senza chiedere, anche nei propri
programmi. Niente è cifrato, e ogni blocco porta il nominativo di chi trasmette. Il
codice sorgente di StyXmtr è pubblico su github.com/DL1EGL/StyXmtr. Vi trovate anche
un piccolo programma di riferimento in Python, `tools/alt_modem_reference.py` (sezione
17.10).

### 17.1 Panoramica

| Grandezza | Valore |
|---|---|
| Modulazione | una portante, BPSK, QPSK, 8PSK o 16APSK |
| Velocità di simbolo | 2100 simboli/s |
| Forma d'impulso | radice di coseno rialzato, roll-off 0,2, ±12 simboli |
| Centro nel segnale BF | 1550 Hz |
| Banda occupata | 2520 Hz, da 290 a 2810 Hz sopra la frequenza di trasmissione (USB) |
| Protezione dagli errori | LDPC con rapporto 1/2, 2/3 o 3/4, parola di codice di 16200 o 3240 bit |
| Trasmissione | una serie di blocchi senza pausa, da 0,50 a 8,65 s per blocco |

StyXmtr trasmette il segnale BF in USB-D, quindi senza equalizzatore e compressore. In
LSB-D è speculare, e allora anche l'altra stazione deve impostare LSB. Un ricevitore
non deve sapere nulla di ampiezza, livello scelto o fase della portante: tutto sta nel
segnale.

Così nasce una trasmissione: nome del file e file formano una serie di byte, il
**trasferimento** (17.2). Chi trasmette la taglia in pezzi e mette ognuno in un blocco
(17.3). I bit del blocco vengono rimescolati con numeri casuali, protetti dagli errori
e riordinati (17.4, 17.5). Diventano simboli, a cui si aggiungono simboli noti per il
ricevitore (17.6), e alla fine c'è il segnale BF (17.7).

In tutto questo capitolo i numeri di più byte cominciano dal byte più alto, e i byte
dal bit più significativo. CRC-32 è la somma di controllo usata anche da ZIP e PNG
(polinomio 0x04C11DB7, riflesso, valore iniziale e XOR finale 0xFFFFFFFF).

In più punti servono numeri casuali fissi. Vengono da un piccolo generatore
(xorshift32) che parte da un seme (seed) diverso per ogni scopo:

```
next():                                  # 32-bit unsigned, state = seed at first
    state ^= state << 13
    state ^= state >> 17
    state ^= state << 5
    return state
```

### 17.2 Il trasferimento

| Byte | Contenuto |
|---|---|
| 1 | lunghezza L del nome del file, da 0 a 80 |
| L | nome del file in ASCII stampabile (da 0x20 a 0x7E). StyXmtr sostituisce gli altri caratteri con «_» e accorcia i nomi troppo lunghi prima dell'estensione |
| resto | il file, invariato |

Il trasferimento ha un **identificativo**: il CRC-32 di tutti i suoi byte. Lo stesso
file con lo stesso nome ha quindi sempre lo stesso identificativo. Tutte le posizioni
in questo capitolo contano dal byte di lunghezza, che ha la posizione 0.

StyXmtr accetta file fino a 4 MiB (4194304 byte) e rifiuta quelli vuoti. Conserva
immagini (JPEG, JPEG 2000, PNG, GIF, BMP, AVIF e il formato di 17.11) e le estensioni
`.txt`, `.adi`, `.csv`, `.gpx` e `.pdf`. Tutto il resto lo scarta. Le proprie immagini di
solito le rimpicciolisce e le trasmette nel formato di 17.11. Un file JPEG o JPEG 2000
già più piccolo parte invariato.

Un **messaggio** è un normale file con estensione `.txt`. StyXmtr trasmette al
massimo 200 caratteri e mostra come messaggi i file di testo fino a 1000 byte. Il
testo è in UTF-8 o Windows-1252: ciò che non è UTF-8 valido, StyXmtr lo legge come
Windows-1252. Il nome è libero. StyXmtr usa data e ora UTC e un trattino, per
esempio `261227143000-.txt`.

### 17.3 Il blocco

Ogni blocco sta in piedi da solo. Dice a quale trasferimento appartiene e in quale
punto vanno i suoi byte. I blocchi possono quindi arrivare in qualsiasi ordine,
arrivare due volte o essere rimandati più tardi a un altro livello.

Il carico utile di un blocco:

| Byte | Contenuto |
|---|---|
| 1 | formato: 0x10 per un pezzo, 0x11 per un blocco di riserva (vedi sotto). Scartare altri valori |
| 4 | identificativo del trasferimento |
| 3 | lunghezza dell'intero trasferimento in byte |
| 3 | posizione di questo pezzo |
| 2 | lunghezza di questo pezzo, almeno 1 |
| 9 | nominativo, 12 caratteri di 6 bit ciascuno |
| … | il pezzo, poi byte zero fino alla dimensione fissa |
| 4 | CRC-32 di tutto ciò che precede, compresi i byte zero |

Nel nominativo 0 vuol dire «nessun carattere», lo termina e riempie il resto. Da 1 a
26 sono A-Z, da 27 a 36 le cifre 0-9, 37 è «/». Da 38 a 63 non compaiono, StyXmtr li
ignora. «DL1EGL» dà 4, 12, 28, 5, 7, 12 e sei volte 0.

Quanto ci sta dipende dal livello e dalla lunghezza del blocco. n sono i bit della
parola di codice, k i bit di dati che contiene. **Pezzo** è la lunghezza massima del
pezzo, cioè il carico utile meno 26:

| Numero di modo | Modo | n | k | Carico utile, byte | Pezzo, byte | Simboli | Durata |
|---|---|---|---|---|---|---|---|
| 0 | BPSK 1/2 | 16200 | 8100 | 1012 | 986 | 18160 | 8,65 s |
| 1 | BPSK 1/2 | 3240 | 1620 | 202 | 176 | 3760 | 1,79 s |
| 2 | QPSK 1/2 | 16200 | 8100 | 1012 | 986 | 9160 | 4,36 s |
| 3 | QPSK 1/2 | 3240 | 1620 | 202 | 176 | 1960 | 0,93 s |
| 4 | QPSK 3/4 | 16200 | 12150 | 1518 | 1492 | 9160 | 4,36 s |
| 5 | QPSK 3/4 | 3240 | 2430 | 303 | 277 | 1960 | 0,93 s |
| 6 | 8PSK 2/3 | 16200 | 10800 | 1350 | 1324 | 6160 | 2,93 s |
| 7 | 8PSK 2/3 | 3240 | 2160 | 270 | 244 | 1360 | 0,65 s |
| 8 | 16APSK 2/3 | 16200 | 10800 | 1350 | 1324 | 4660 | 2,22 s |
| 9 | 16APSK 2/3 | 3240 | 2160 | 270 | 244 | 1060 | 0,50 s |
| 10 | 16APSK 3/4 | 16200 | 12150 | 1518 | 1492 | 4660 | 2,22 s |
| 11 | 16APSK 3/4 | 3240 | 2430 | 303 | 277 | 1060 | 0,50 s |

Il carico utile diventa bit e riempie i primi dei k bit di dati. I bit che avanzano
alla fine, perché k non è multiplo di 8, sono 0.

Quali blocchi scegliere sta a voi. StyXmtr trasmette blocchi lunghi al livello scelto.
Il resto parte in blocchi corti, un modo più in alto nella tabella (dopo QPSK 3/4,
quindi, QPSK 1/2; BPSK 1/2 resta com'è), se insieme hanno meno simboli di un blocco
lungo.

I **blocchi di riserva** sono facoltativi. Ognuno sostituisce un qualsiasi blocco perso.
Immaginate una somma di controllo da cui si può ricalcolare un pezzo mancante: con due
blocchi di riserva sono due pezzi, non importa quali. Un trasmettitore può ometterli e un
ricevitore semplice può ignorarli. Sono costruiti come sopra, con queste differenze: il
formato è 0x11. Al posto della posizione c'è il numero r del blocco di riserva, da 0. La
lunghezza è S, e al posto del pezzo seguono S byte calcolati dall'intero trasferimento
(codice di Cauchy):

```
K = ceil(total / S),   piece i = bytes i*S .. i*S + S-1 of the transfer, then zeros
spare block r = 0, 1, ...:
    byte j = sum over i = 0 .. K-1 of  (piece i)[j] * inverse((255 - r) XOR i)
GF(256), polynomial 0x11D:  a + b = a XOR b,   2 * a = a << 1, XOR 0x11D if above 255
K + number of spare blocks <= 256
```

S è libero, purché entri nel blocco. StyXmtr prende il pezzo più grande del livello dalla
tabella e aggiunge i blocchi di riserva alla fine, come blocchi lunghi dello stesso
livello. Con il 10 o il 20 % trasmette quella quota di K, arrotondata. Da K = 256 in poi, e
quando ritrasmette delle parti, non ne trasmette nessuno.

### 17.4 Scrambling e protezione dagli errori

Prima i k bit di dati passano per lo **scrambling**: ogni bit è combinato in XOR con
il bit più alto del numero casuale successivo, seme 5, ripartendo da capo a ogni
blocco. Vale anche per i bit zero che avanzano alla fine.

Poi viene il **codice LDPC**. Aggiunge m = n − k bit di parità ai k bit di dati. I bit
di dati sono divisi in gruppi di Z bit. Per ogni gruppo la tabella in 17.5 dà una
serie di numeri t:

```
Z = n / 60,   m = n - k,   q = m / Z,   sum[0..m-1] = 0
for every group g = 0, 1, ...                         # k / Z groups of Z data bits
    for every number t of group g in the table
        for z = 0 .. Z-1
            sum[(t + z * q) mod m] ^= data[g * Z + z]
parity[0] = sum[0]
parity[i] = parity[i-1] ^ sum[i]                      # i = 1 .. m-1
codeword  = data[0..k-1], parity[0..m-1]
```

Per il ricevitore vuol dire: il controllo i comprende tutti i bit di dati che agiscono
su sum[i], più parity[i] e, tranne per i = 0, parity[i−1]. Insieme danno sempre 0.

Infine gli n bit vengono **riordinati**, così un breve disturbo colpisce solo un poco
molti punti della parola di codice:

```
place = [0, 1, ..., n-1],   seed 4
for i = n-1 down to 1:
    j = next() mod (i + 1)
    swap place[i], place[j]
sent[place[i]] = codeword[i]                          # i = 0 .. n-1
```

### 17.5 Le tabelle dei sei codici

Ogni gruppo è una serie di numeri. I primi gruppi hanno ciascuno una riga propria, poi
seguono gruppi di tre numeri, separati da «|». Tra parentesi è indicato quanti gruppi
hanno quale lunghezza. I gruppi si contano da sinistra a destra e dall'alto in basso.

```
n = 16200, k =  8100   (12 x 8, 18 x 3)
958 2372 3399 3438 3717 4186 5059 6291
1765 2306 3335 3784 5172 5591 6764 8090
203 1293 3077 3486 4093 5304 5865 6217
1118 1261 5679 6174 6299 6390 7162 7870
262 1144 1626 3198 5617 7633 7790 7990
1152 1154 3149 4531 4558 4916 5567 6405
1765 2243 2793 5277 5449 6455 6848 7726
1075 1081 2730 3133 6101 6111 6452 7908
2733 3429 3979 4040 4512 4656 6427 6536
1043 2877 2927 5895 6051 6524 6744 6862
1264 1678 2855 3062 3638 5470 7546 7710
1319 1742 2594 4405 5565 5771 7914 7990
186 851 1265 | 3198 5853 6510 | 206 796 7272 | 559 1058 1351 | 2878 4197 5584
293 1029 5609 | 2331 2647 4730 | 1633 4252 4937 | 1833 4872 7356 | 6104 6253 6985
1578 2241 5374 | 780 3729 7519 | 893 4647 5170 | 292 3007 5941 | 1901 3788 5522
1739 1755 2514 | 3688 4637 7775 | 4876 4916 5450
```

```
n = 16200, k = 10800   (4 x 13, 36 x 3)
281 378 796 1027 2929 2940 3699 4064 4103 4250 4431 4715 5292
134 2282 2447 2510 2645 3117 3193 3621 4308 4469 4806 4972 5138
440 871 1442 1715 1846 2323 2725 3417 3536 4379 4688 4774 4793
229 585 740 784 957 1081 1526 1691 1699 2203 3113 3850 4978
3456 4568 5247 | 1842 2074 3844 | 2000 2492 2735 | 125 3649 4748 | 296 2511 4917
3413 3703 4761 | 1838 2687 4355 | 319 2294 2624 | 1742 2506 2590 | 1231 2373 2932
555 863 3427 | 908 2574 5232 | 141 1497 2542 | 1686 1929 4324 | 2330 3396 4880
738 4885 5339 | 971 2206 3343 | 2618 4213 5042 | 37 368 3079 | 492 4756 4949
1075 1234 5365 | 861 1070 2940 | 2824 3607 5051 | 1950 3054 4304 | 1235 3242 4919
753 3989 4172 | 1797 2163 2741 | 245 1540 1826 | 1936 5028 5298 | 4267 4438 5255
201 434 2510 | 116 599 727 | 1769 1797 1833 | 632 666 4888 | 1340 1711 3182
3644 5303 5325
```

```
n = 16200, k = 12150   (5 x 12, 40 x 3)
85 504 544 810 1058 1557 1627 1832 2036 3043 3665 3959
20 1095 1257 1915 2494 2621 2706 3393 3399 3481 3553 3728
299 868 1000 1092 1877 2676 2753 3116 3348 3586 3589 3847
359 530 857 1068 1116 1195 1965 2047 2266 3169 3714 3883
52 582 1245 1596 2101 2168 2435 2522 2808 2816 3279 3824
1559 1868 3660 | 69 583 2267 | 146 2256 3740 | 760 3882 4039 | 258 2182 2626
2187 2564 2783 | 666 2497 2610 | 1337 2635 3256 | 864 1693 3679 | 708 2690 3161
1225 2451 3825 | 1107 1670 3286 | 364 2234 3307 | 843 1703 3943 | 2507 3714 4046
1075 1578 3474 | 1452 3606 3913 | 545 1696 3994 | 1298 1931 3412 | 239 1322 2805
873 1762 3182 | 656 2038 3387 | 1460 1666 2378 | 135 2204 2800 | 351 2059 3489
3379 3728 3768 | 1500 2556 3343 | 477 3639 3770 | 3482 3599 3730 | 2986 3041 3982
578 1422 3456 | 1451 3197 3693 | 1574 3745 3832 | 2638 3391 3770 | 2454 2640 3004
555 957 1029 | 1000 1169 3531 | 1211 3812 3983 | 1897 2599 3988 | 3151 3228 3875
```

```
n =  3240, k =  1620   (12 x 8, 18 x 3)
208 452 669 678 747 826 1009 1251
355 476 665 754 1032 1121 1364 1610
53 243 617 696 823 1074 1185 1237
34 232 301 640 1139 1508 1530 1608
216 234 628 914 917 969 1122 1289
346 443 553 1055 1106 1315 1372 1550
213 218 542 621 1219 1227 1291 1567
559 672 780 795 911 950 1286 1300
183 585 587 1192 1221 1313 1334 1363
242 359 516 871 1134 1150 1578 1615
37 161 237 245 646 720 909 1354
556 758 997 1018 1150 1291 1427 1462
418 1131 1525 | 86 1214 1265 | 139 170 353 | 48 694 1589 | 465 843 1584
732 902 1329 | 941 1388 1483 | 216 567 690 | 237 1089 1303 | 124 668 1034
262 1318 1398 | 965 1022 1547 | 196 991 1443 | 204 535 769 | 1050 1070 1117
596 702 1450 | 143 756 1109 | 261 1511 1605
```

```
n =  3240, k =  2160   (4 x 13, 36 x 3)
41 78 156 207 580 589 739 804 823 850 891 955 1052
34 442 487 510 525 633 637 721 868 889 966 992 1038
126 205 244 434 693 743 795 868 919 982 1000 1051 1056
88 94 269 273 301 337 366 591 652 850 855 963 1025
344 496 1077 | 162 198 1027 | 99 680 961 | 815 1014 1067 | 60 171 222
43 188 865 | 53 109 618 | 37 890 1052 | 164 746 779 | 236 293 527
662 996 1071 | 623 790 929 | 392 441 737 | 180 774 945 | 75 146 738
359 684 808 | 144 783 885 | 119 371 535 | 448 578 642 | 517 921 1069
12 974 1010 | 166 467 833 | 56 150 360 | 207 533 989 | 298 994 1045
171 403 762 | 0 836 912 | 395 981 1044 | 519 817 1066 | 166 668 725
259 420 950 | 493 883 1037 | 55 401 751 | 364 658 1028 | 669 734 827
252 376 742
```

```
n =  3240, k =  2430   (5 x 12, 40 x 3)
25 99 109 150 218 312 322 362 416 613 725 794
16 68 132 259 352 411 524 534 588 656 695 715
14 42 106 142 159 212 348 370 561 570 604 808
0 123 209 278 319 332 441 446 560 579 646 763
31 207 230 238 292 310 453 581 591 668 707 765
317 750 778 | 16 657 800 | 369 666 731 | 153 217 539 | 218 739 760
212 618 716 | 278 710 792 | 31 69 389 | 112 336 424 | 163 705 775
189 672 793 | 35 244 675 | 106 201 670 | 146 262 284 | 303 488 782
171 642 798 | 464 668 808 | 19 541 770 | 266 585 789 | 392 565 577
123 184 541 | 231 337 730 | 8 119 165 | 455 553 567 | 56 422 789
478 754 797 | 410 420 631 | 132 636 809 | 400 536 774 | 228 368 562
59 125 568 | 204 274 516 | 62 115 555 | 307 533 626 | 316 447 483
53 511 576 | 154 204 206 | 423 460 763 | 80 497 742 | 44 360 762
```

### 17.6 I simboli di un blocco

| Simboli | Parte |
|---|---|
| 96 | preambolo: simboli QPSK noti, seme 4024 |
| 64 | numero di modo, BPSK |
| poi 90 e 10 alternati | 90 simboli di dati, 10 piloti, finché tutti gli n bit sono trasmessi |

Ogni blocco termina con 10 piloti. Il successivo segue subito, senza pausa.

**Assegnazione dei bit.** Ogni simbolo prende 1, 2, 3 o 4 bit da `sent`, il primo è il
più significativo. Gli angoli sono in gradi, il modulo è 1, tranne che in 16APSK:

```
BPSK     0: 0       1: 180
QPSK     00: 45     01: 135     10: 315     11: 225
8PSK     000: 22.5  001: 67.5   010: 157.5  011: 112.5
         100: 337.5 101: 292.5  110: 202.5  111: 247.5
16APSK   0000: 45   0001: 315   0010: 135   0011: 225     r = R
         0100: 15   0101: 345   0110: 165   0111: 195     r = R
         1000: 75   1001: 285   1010: 105   1011: 255     r = R
         1100: 45   1101: 315   1110: 135   1111: 225     r = R / 2.85
         R = 2.85 * sqrt(16 / (4 + 12 * 2.85^2)) = 1.13170
```

**Preambolo e piloti** sono simboli QPSK. Il loro valore da 0 a 3 sono i due bit più
alti del numero casuale successivo. I piloti hanno il seme 3 e proseguono per tutto il
blocco: i primi 10 valori per il primo gruppo, i 10 seguenti per il secondo. Ogni
blocco ricomincia da capo.

**Il numero di modo** m è nella tabella di 17.3. Viene trasmesso come una di dodici
sequenze di Walsh. Sono sequenze di 64 segni che a due a due differiscono esattamente
in metà dei posti, e quindi si distinguono anche con un segnale debole:

```
for i = 0 .. 63:                                      # seed 2, m = mode number
    r      = next() >> 31
    w      = (number of ones in (m AND i)) mod 2
    out[i] = -1 if r != w else +1
```

### 17.7 La forma del segnale

I simboli di tutti i blocchi formano una sola serie di N simboli. Ognuno riceve la
forma di un impulso a radice di coseno rialzato, e il tutto viene spostato a 1550 Hz:

```
T = 1 / 2100 s,   b = 0.2
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(u) otherwise  = (sin(pi u (1-b)) + 4 b u cos(pi u (1+b))) / (pi u (1 - (4 b u)^2))
h(u)            = 0  for u < -12 and for u >= 12      (u in symbols)

x(t) = sum over i = 0 .. N-1 of  symbol[i] * h(t/T - 12 - i)
a(t) = Re( x(t) * exp(j 2 pi * 1550 Hz * t) ) / max |x|       (t = 0 at sample 0)
```

La serie dura (N + 24) / 2100 secondi, arrotondati per difetto a campioni interi.
Prima StyXmtr trasmette 0,4 s di silenzio, perché il trasmettitore sia di sicuro
attivo, e dopo 0,2 s. La frequenza di campionamento è libera, StyXmtr usa 16000 Hz.
«max |x|» è il picco più alto dell'inviluppo, misurato su questi campioni. StyXmtr
modula fino a 0,891 di quel valore (−1 dBFS). Non tosate il segnale: costa margine,
soprattutto in 16APSK.

### 17.8 Ricevere

Come lavora un ricevitore è libero. Così fa StyXmtr, ed è facile da riprodurre:

1. Mescolare la BF da 1550 Hz a 0 Hz e filtrarla con lo stesso impulso a radice di
   coseno rialzato. Bastano quattro campioni per simbolo.
2. Cercare il preambolo: confrontare in ogni punto con i 96 simboli noti. Perché uno
   scarto di frequenza non disturbi, StyXmtr somma i simboli a 8 a 8 e poi prova
   scarti fino a ±64 Hz a passi di 8 Hz. Conta la quota di energia che corrisponde al
   preambolo. Perché non disturbi nemmeno uno scarto maggiore, cerca in cinque bande
   affiancate, spostate di 0, ±128 e ±256 Hz. Ognuna richiede un filtro proprio, perché
   con uno scarto troppo grande il filtro taglia il segnale.
3. Leggere il numero di modo: provare tutte le dodici sequenze. Insieme al preambolo
   danno anche lo scarto con la precisione di 1 Hz. Ora la lunghezza del blocco è
   nota.
4. Quando il blocco è completo, ricavare da preambolo, numero di modo e piloti il
   clock, la frequenza esatta e la sua deriva. Il clock conta: se le schede audio
   differiscono di 50 ppm, alla fine del blocco più lungo sono già 0,9 simboli.
   StyXmtr compensa fino a 60 ppm.
5. Stimare di continuo la fase della portante dai simboli noti e compensarla.
6. Calcolare da ogni simbolo di dati una probabilità per ogni bit, ripristinare
   l'ordine e decodificare il codice LDPC in modo iterativo (belief propagation).
7. Se non riesce, aiutano i bit provvisori: con essi si stima meglio la fase e si
   decodifica ancora una volta. StyXmtr lo fa fino a quattro volte.
8. Annullare lo scrambling, verificare CRC-32 e formato, scrivere il pezzo nella sua
   posizione.
9. Se ci sono almeno tanti blocchi di riserva con lo stesso S quanti sono i pezzi (di S
   byte ciascuno) a cui manca qualcosa, questi si possono calcolare: togliere da ogni
   blocco di riserva i pezzi noti, poi risolvere il sistema di equazioni lineari in
   GF(256). Ha sempre esattamente una soluzione.

Quando ci sono tutti i byte di un trasferimento, il loro CRC-32 deve dare
l'identificativo. Altrimenti scartatelo. Più trasferimenti possono alternarsi, StyXmtr
conserva gli ultimi otto. Non fidatevi di nessun numero del blocco prima di averlo
verificato: la lunghezza del pezzo deve stare nel blocco, posizione più lunghezza nel
trasferimento (per un blocco di riserva: K + r al massimo 255), e questo non può superare 4 MiB più il nome. Anche il nome del file può
essere pericoloso, per esempio se contiene un percorso.

Per StyXmtr le due stazioni insieme possono essere al massimo a circa 320 Hz dalla
frequenza, e questa può spostarsi fino a 1,5 Hz al secondo. La tabella seguente dà
l'S/N necessario in 3 kHz di banda. Con questi valori nella simulazione sono arrivati
1500 blocchi su 1500, con rumore bianco, fino a ±30 Hz di scarto, ±0,5 Hz/s di deriva
e ±20 ppm di errore di clock:

| BPSK 1/2 | QPSK 1/2 | QPSK 3/4 | 8PSK 2/3 | 16APSK 2/3 | 16APSK 3/4 |
|---|---|---|---|---|---|
| −2,8 dB | 0,3 dB | 3,4 dB | 6,0 dB | 8,3 dB | 10,0 dB |

**Richiedere ciò che manca.** Una richiesta è un normale trasferimento con il nome di
file `req.alt`. Il nominativo nel blocco dice chi richiede. Il file contiene:

| Byte | Contenuto |
|---|---|
| 1 | formato, sempre 0x01 |
| 4 | identificativo del trasferimento in questione |
| 3 | la sua lunghezza in byte |
| 3 + 3 ciascuna | posizione e lunghezza di ogni parte mancante |

Sono da 1 a 100 parti, in ordine crescente e con uno spazio tra l'una e l'altra. Se i
buchi sono di più, l'ultima parte arriva fino alla fine dell'ultimo buco. StyXmtr
trasmette le richieste in QPSK 1/2, o in BPSK 1/2 se l'immagine è arrivata così. Per i
blocchi vale la regola di 17.3, quindi le richieste brevi partono come blocco corto in
BPSK 1/2. Chi ha trasmesso il file rimanda questi byte in nuovi blocchi con lo stesso
identificativo, a qualsiasi livello. StyXmtr usa un livello più robusto di prima.

**Richiedere e ritrasmettere automaticamente.** Entrambe le cose sono facoltative.
In StyXmtr le attiva l'operatore con **REQ Auto** e **REQ Ack Auto**. Se anche il
suo programma lo fa, è meglio rispettare gli stessi tempi, così le stazioni non
trasmettono una sopra l'altra:

* **Richiedere:** dopo la fine della trasmissione attendere 4 s più un tempo casuale
  fino a 3 s. Se intanto comincia una trasmissione, attendere di nuovo dopo di essa.
  Per ogni trasferimento partono al massimo due richieste. Se la prima non ha
  portato nulla di nuovo, la seconda segue non prima di 15 s dopo la fine della
  prima, più la stessa attesa che la precedeva. I 15 s ripartono dopo ogni segnale di
  un'altra stazione. Se mancano parti di più trasferimenti, StyXmtr le chiede a turno,
  ciascuno con una richiesta propria e con le stesse attese in mezzo.
* **Ritrasmettere:** attendere finché per 9 s non si è sentito nessun segnale
  dell'ALT-Modem. È più dell'attesa prima di una richiesta. Così tutte le stazioni
  possono chiedere, e una sola ritrasmissione con tutte le parti richieste basta per
  tutte. StyXmtr ritrasmette automaticamente al massimo tre volte per trasferimento.
* **Solo la stazione interessata:** StyXmtr tiene pronti i suoi ultimi otto
  trasferimenti. Se non conosce l'identificativo o una parte è fuori dal file, tace.
  Se manca qualcosa in una richiesta, nessuno la richiede di nuovo.
* **Stessa frequenza:** StyXmtr risponde solo se la frequenza impostata dista al
  massimo 100 Hz da quella del trasferimento.

Attraverso un satellite si sente sé stessi. Per questo StyXmtr ignora tutto ciò che
arriva durante la propria trasmissione e fino a 1 s dopo. Solo nell'autotest tratta
la propria trasmissione come quella di un'altra stazione. Anche per il suo programma
è un buon modo di verificare richiesta e ritrasmissione senza una seconda stazione.

### 17.9 Valori di prova

Con questi valori potete verificare passo per passo il vostro trasmettitore:

```
QPSK values, seed 4024, 0..23  020113112230022133000120        (preamble)
QPSK values, seed 3,    0..19  00211031033222013203            (pilots)
mode symbols, m = 1            +-+-----+-++++++--+--+-++-++++-+
                               +++---++++-++---++++++-+++--+---
place[0..5], n = 3240          0 1631 764 2167 1393 2664
place[0..5], n = 16200         10953 41 4838 1821 857 9892
CRC-32("123456789")            CBF43926

CRC-32 of the codeword (packed into bytes), data all 0 except first and last bit = 1:
  n = 16200, k =  8100         70BB044E
  n = 16200, k = 10800         6963CAEF
  n = 16200, k = 12150         0CBD54E1
  n =  3240, k =  1620         0B7E1F5C
  n =  3240, k =  2160         9F57FE78
  n =  3240, k =  2430         017AB1F8

file "hallo.txt" with the 5 bytes "Hallo", DL1EGL, one block with mode number 1:
  transfer                     0968616C6C6F2E74787448616C6C6F
  id                           09B602CF
  payload, 202 bytes           1009B602CF00000F000000000F10C7051CC000000000
                               0968616C6C6F2E74787448616C6C6F, 161 x 00, ACAE8E90
  sent[0..47]                  000001111100110101110101000010001011011011000100
  symbols                      3760
  audio at 16000 Hz            28830 samples, sum of squares 3939.143
    samples 4000..4005         -0.527524 -0.435602 -0.187894 0.141498 0.439789 0.586853

spare blocks for the same transfer, S = 6 (K = 3), callsign and mode as above:
  inverse of 255, 254, 253     253 126 255
  r = 0                        24D0B8D42EE6
  r = 1                        23561660B5A7
  payload for r = 1            1109B602CF00000F000001000610C7051CC000000000
                               23561660B5A7, 170 x 00, EE6FC954
request for id 9A0B1C2D, 21000 bytes, missing 1404..4211 and 20500..20999:
                               019A0B1C2D00520800057C000AF80050140001F4
```

I campioni valgono per la sola serie, senza il silenzio prima e dopo, calcolati con
max |x| = 1 (17.7). Verificano in un colpo forma dell'impulso, posizione nel tempo e
portante.

### 17.10 Il programma di riferimento

`tools/alt_modem_reference.py` è un piccolo encoder e decoder in Python che richiede
solo numpy. È scritto basandosi soltanto su questo capitolo, senza alcuna parte di
StyXmtr. Lo abbiamo verificato con StyXmtr in entrambe le direzioni.

```
python alt_modem_reference.py encode foto.jp2 DL1EGL 1 alt.wav --rate 48000
python alt_modem_reference.py encode foto.jp2 DL1EGL 1 alt.wav --reserve 10
python alt_modem_reference.py decode registrazione.wav --out cartella
python alt_modem_reference.py request registrazione.wav DL2XYZ request.wav
python alt_modem_reference.py encode foto.jp2 DL1EGL 0 again.wav --parts 1404..4211,20500..20999
python alt_modem_reference.py pack foto.jpg foto.sxp --quality 50
python alt_modem_reference.py unpack foto.sxp foto.png
python alt_modem_reference.py selftest
```

`encode` scrive una trasmissione in un file WAV: file, nominativo, livello da 0 (BPSK
1/2) a 5 (16APSK 3/4). Immessa in un trasmettitore SSB in USB, è una trasmissione
dell'ALT-Modem sulla frequenza impostata. Senza `--rate` sono 48000 campioni al
secondo. `--reserve` aggiunge blocchi di riserva, in percentuale dei blocchi lunghi.

`decode` legge la BF di un ricevitore SSB in USB da un file WAV mono. Mostra ogni
blocco con livello, nominativo e posizione, e con `--out` salva i file completi. È
pensato per le registrazioni, non per la ricezione dal vivo. Abbiamo letto con
entrambi quattro registrazioni fatte via QO-100: in QPSK e 8PSK sono usciti gli stessi
file, in 16APSK al limite StyXmtr ha letto un blocco in più in due di esse.

`request` cerca in una registrazione l'ultimo trasferimento incompleto e scrive la
relativa richiesta, con il nominativo della stazione che chiede. `encode` con
`--parts` è la risposta: trasmette di nuovo solo questi byte del trasferimento. Le
posizioni sono nell'output di `decode`. Il file e il suo nome devono essere gli
stessi della prima volta, altrimenti cambia l'identificativo. Il programma non
risponde da solo.

`selftest` verifica i valori di 17.9 e legge una trasmissione rumorosa a ogni livello,
più una a cui mancano due blocchi.

`pack` e `unpack` convertono immagini nel formato di 17.11 e viceversa. `unpack` accetta
anche un file che finisce a metà e mostra ciò che si vede fino a quel punto. Solo questi
due richiedono in più Pillow 11.3 o successivo, perché contiene un codec AV1.

### 17.11 Il formato di immagine

Per l'ALT-Modem un'immagine è un file come tutti gli altri, quindi può trasmettere anche
JPEG o PNG. Per le proprie immagini StyXmtr usa un formato che mostra qualcosa già
durante il trasferimento: una piccola **anteprima** di tutta l'immagine, poi l'immagine
nitida in **strisce** orizzontali. Ogni parte si legge da sola. Un buco costa perciò
soltanto la striscia in cui si trova.

Il nome del file finisce in `.sxp`, ma il formato si riconosce dai primi quattro byte:

| Byte | Contenuto |
|---|---|
| 4 | Contrassegno «SXP1» (53 58 50 31) |
| 2 | Larghezza W in pixel |
| 2 | Altezza H in pixel |
| 2 | Altezza S di una striscia, pari e almeno 16 |
| 3 | Lunghezza dell'anteprima in byte |
| 3 ciascuna | Lunghezza di ogni striscia in byte, dall'alto in basso |
| … | l'anteprima |
| … | le strisce, dall'alto in basso |

Le strisce sono H / S, arrotondato per eccesso. Tutte sono larghe W pixel e alte S,
l'ultima è alta quanto resta. L'anteprima ha un quarto della larghezza e dell'altezza,
sempre arrotondato per eccesso. Un'immagine può avere al massimo 8192 pixel per lato e 16
milioni di pixel in tutto.

L'anteprima e le strisce sono ciascuna una singola immagine fissa in **AV1**, come quelle
dei file AVIF:

* 8 bit per colore, risoluzione dei colori 4:2:0. Ogni valore di colore sta al centro dei
  suoi quattro pixel.
* Colori sRGB, convertiti con la matrice di BT.601, intervallo completo da 0 a 255. Vale
  sempre, qualunque cosa dica l'intestazione AV1.
* Ogni OBU, cioè ogni sezione del flusso di dati AV1, indica la propria lunghezza.
  StyXmtr omette il Temporal Delimiter iniziale (12 00), perché qui non dice nulla.

Quanto comprimere lo decide lei. Il ricevitore non ha bisogno di nessuno dei valori
seguenti. Servono solo se le sue immagini devono essere grandi più o meno come
quelle di StyXmtr:

* Strisce alte 64 pixel. Con 128 pixel si risparmia circa il 4 % dei dati, ma
  l'immagine diventa nitida a passi più grossi. Con 32 pixel ne serve dal 16 al 19 %
  in più.
* Encoder libaom con `tune=iq`, `cpu-used` 6 e quantizzatore fisso da 0 a 63: 60 per
  *Low*, 52 per *Normal*, 44 per *High* e 46 per l'anteprima.
* Al massimo 0,3, 0,6 o 1 bit per pixel per tutto il file. Se è più grande, StyXmtr
  alza il quantizzatore delle strisce a passi di 3 finché rientra o si arriva a 63.

Così un ricevitore mostra l'immagine: appena ci sono l'intestazione e le lunghezze, sa
dove si trova ogni parte. Quando l'anteprima è completa, la ingrandisce a tutta
l'immagine. Ogni striscia completa va sopra, al suo posto. Anche qui controlli ogni
numero prima di riservare memoria, e scarti le parti la cui dimensione non corrisponde
all'intestazione.

Per la verifica, un'immagine di 32 × 32 pixel in due strisce, lunga 140 byte:

```
5358503100200020001000002D0000260000260A081808BF6880868342322117878786218492
493E454000903EB0D3FD8AFADE26CCE04E70A5B3EB6594A61A120A091810FFED1010D0684032
1917878786218492493E400000AEBC3B178082A6FBBDED131ED00A091810FFED1010D0684032
1917878786218492493E400000AEBC3B177CB5818CC9051594D0
```

L'anteprima comincia al byte 19, le strisce a 64 e 102. La metà superiore ha il colore RGB
200, 40, 40, quella inferiore 30, 60, 190. Il suo risultato può differire di 1, secondo
l'arrotondamento.
