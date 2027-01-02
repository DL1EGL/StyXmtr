# StyXmtr – Manuel

*Version 0.8.4b32 (bêta), 2 janvier 2027*

---

## 1. De quoi s'agit-il

**StyXmtr** fait d'un ADALM-Pluto ou d'un Pluto Plus un transceiver. Il reçoit
et émet via le satellite QO-100 et directement sur 2 m, 70 cm, 23 cm et
13 cm. Dans la mesure où votre Pluto couvre la plage de fréquences, la
réception est aussi possible de 70 MHz à 6 GHz.

Le programme tourne sous Windows, sur Mac avec puce Apple et sur le Raspberry
Pi. Le Pluto peut être branché sur le même ordinateur ou sur un Pi près de la
parabole, que StyXmtr joint par le réseau. LogRunner, le carnet de trafic du
même auteur, peut se joindre à StyXmtr et partager l'appareil.

### Ce que StyXmtr sait faire

* **Réception** en USB, LSB, CW, CW-R, AM, N-FM, les modes de données USB-D, LSB-D, CW-D
  et CW-R-D, ainsi que RADE V1 et V2 (voix numérique de FreeDV) et la
  radiodiffusion FM (WFM, écoute seule).
* **Grande cascade** avec plan de bande, annonces DX et repères de mémoire,
  plus une vue détaillée autour du VFO et du son.
* **Correction par balise sur QO-100** : le LNB dérive avec la température.
  StyXmtr mesure la balise en continu et retire l'écart, en réception
  seulement. StyXmtr ne synchronise pas le signal d'émission.
* **Émission** avec compresseur, écrêteur, bande passante d'émission, roger
  beep, VOX avec anti-VOX, égaliseur de microphone, aide au réglage et un
  voice-keyer à huit mémoires.
* **Simplex sur les bandes directes** : pendant que vous émettez sur ces
  bandes, le récepteur est coupé et la cascade s'arrête.
* **VFO A et B**, split, RIT et XIT, touches mémoire, Auto-VFO et Auto-RIT.
* **Instruments** pour le signal, le rapport signal/bruit, la puissance
  d'émission et les températures, plus un historique du S-mètre jusqu'à une
  heure.
* **Transcription** (expérimentale) : StyXmtr écrit ce qui est dit sur QO-100
  et le traduit, si vous le souhaitez, en allemand ou en anglais. Tout est
  calculé sur votre ordinateur.
* **CW Decoder** (expérimental) : StyXmtr écrit la CW reçue sous forme de texte,
  sans Internet et sans second programme.
* **HamDRM** (expérimental) : émettre et recevoir des images numériques et de petits fichiers,
  comme EasyPal et QSSTV. Les parties manquantes peuvent être redemandées.
* **ALT-Modem** (expérimental) : échanger des images et de petits fichiers entre deux StyXmtr,
  plus vite qu'avec HamDRM ou avec moins de signal.
* **Balise multimédia** d'AMSAT-DL : annonces DX, bulletins et fichiers.
* **Sortie pour WSJT-X et FreeDV** dans le protocole du `rigctld` de Hamlib,
  avec sa propre voie audio pour les modes de données.
* **Serveur TCI** : commande et son pour WSJT-X en une seule connexion, sans
  câble virtuel. S'y ajoutent des données I/Q pour les skimmers et les programmes
  de panorama.
* **Partage avec LogRunner** : les deux programmes travaillent en même temps
  sur le même Pluto.
* **Surfaces de contrôle** : Logitech MX Creative Console et n'importe quel
  contrôleur MIDI, avec apprentissage et modèles tout prêts. La console
  fonctionne aussi sans Logi Options+, sur le Raspberry Pi comme sous Windows
  et macOS.
* Interface en six langues, thème clair et sombre.


## 2. Installation

### 2.1 Windows

Lancez `StyXmtr-<version>-win64-setup.exe`. Sans autre choix, il s'installe
pour votre compte uniquement et n'a pas besoin de droits d'administrateur. Si
vous partagez l'ordinateur avec d'autres comptes, choisissez « pour tous les
utilisateurs » dans la première boîte de dialogue.

StyXmtr embarque la bibliothèque du Pluto, libiio. Pour un Pluto sur le
réseau, il ne vous faut rien d'autre. Si le Pluto est branché en USB et que
Windows ne le reconnaît pas, installez le pilote USB d'Analog Devices
(PlutoSDR-M2k-USB-Drivers).

L'installateur demande d'abord sa langue. Lors de la première installation,
StyXmtr reprend aussi cette langue pour son interface. Vous pouvez la changer
à tout moment dans *Paramètres > Apparence*.

Une mise à jour s'installe de la même façon, et l'installateur remplace
l'ancienne version. La langue choisie dans StyXmtr reste inchangée, tant que vous
choisissez dans l'installateur la même langue que la dernière fois. Si vous
en choisissez une autre, StyXmtr passe à cette langue. La
désinstallation conserve vos réglages et vos
enregistrements, car ils ne se trouvent pas dans le dossier du programme.

### 2.2 Mac

Il vous faut macOS 13.3 ou plus récent sur un Mac à puce Apple (M1 ou plus
récent). libiio est intégré à l'application, il n'y a rien d'autre à
installer.

1. Décompressez `StyXmtr-<version>-macos-arm64.zip` et faites glisser
   `StyXmtr.app` dans le dossier *Applications*.
2. Apple n'a pas notarié StyXmtr. La première fois, faites un clic droit sur
   l'application, choisissez *Ouvrir* et confirmez. Ensuite elle démarre
   normalement.
3. macOS demande l'accès au microphone et au réseau local. StyXmtr a besoin
   des deux : le microphone pour émettre, le réseau local pour joindre le
   Pluto et le Pi près de la parabole. Si vous avez refusé par erreur,
   réactivez-le dans *Réglages Système > Confidentialité et sécurité*. Si le
   réseau local ne fonctionne toujours pas, désactivez StyXmtr à cet endroit,
   réactivez-le et relancez-le.

Pour émettre, reliez de préférence le Mac au réseau par câble. En Wi-Fi, le
flux de données vers le Pluto a facilement des trous, et on les entend dans le
signal émis.

### 2.3 Raspberry Pi et PC Linux

Il vous faut Raspberry Pi OS en 64 bits. Décompressez l'archive et lancez le
script d'installation :

```
tar xzf StyXmtr-<version>-linux-arm64.tar.gz
bash StyXmtr/install.sh
```

Le script récupère les paquets nécessaires (Qt 6 et libiio0), place le
programme dans `~/Programme/StyxMTR` et l'ajoute au menu de démarrage sous
*Hamradio*. Il met de côté une version existante et ne la supprime pas. Pour
la Logitech MX Creative Console, il crée une règle udev, afin que StyXmtr
puisse lire le keypad et le dialpad sans droits d'administrateur. Il demande
pour cela une fois le mot de passe sudo (section 9.5).

Sur un PC Linux (x86_64), c'est pareil. L'archive qui convient dépend du Qt de
votre système. Debian 13, LMDE 7, Ubuntu 26.04 et Linux Mint 23, qui repose
dessus, fournissent Qt 6.8 ou plus récent ; prenez-y
`StyXmtr-<version>-linux-x64.tar.gz`. Linux Mint 22 et Ubuntu 24.04 n'ont que
Qt 6.4. Pour eux il existe `StyXmtr-<version>-linux-x64-qt.tar.gz`. Elle apporte
son propre Qt et pèse donc environ 140 Mo. Le script ne récupère alors que les
bibliothèques système dont Qt a besoin. Si vous prenez la mauvaise archive, le
script vous indique la bonne. La recherche d'une nouvelle version reste elle
aussi fidèle au type installé.

À partir de la version 0.8.1b10, StyXmtr dessine sa fenêtre sur le Pi sans
la puce graphique, avec le processeur seul. Cela semble à l'envers, mais c'est
mesuré : StyXmtr peint de toute façon la cascade et le spectre avec le
processeur, et avec la puce graphique il devrait encore téléverser chaque image
terminée. Sans la puce graphique, StyXmtr a besoin à 0,768 MS/s d'environ la
moitié d'un cœur de CPU au lieu d'un peu moins de six dixièmes, pour autant d'images
par seconde. Si vous voulez quand même la puce graphique, lancez StyXmtr avec
`QSG_RHI_BACKEND=opengl ~/Programme/StyxMTR/styxmtr`. Sous Windows, macOS et sur les PC Linux, rien
ne change.

Si le Pi tourne sans écran à côté du Pluto, près de la parabole, le service
suffit :

```
bash StyXmtr/install.sh --service-only
```

`styxmtr-service` démarre alors à chaque mise sous tension et attend StyXmtr
ou LogRunner sur le PC, sur le port 52100. Le script affiche la clé de
connexion à la fin. Elle se trouve aussi dans
`~/StyXmtr/PlutoService/schluessel.txt`.

Le service crée la clé lui-même à son premier démarrage, une suite aléatoire
de 32 caractères. Il n'y a donc rien à saisir sur le Pi. Vous n'en avez besoin
que sur le PC : dans StyXmtr sous *Paramètres > Radio > Pluto via
StyXmtr-Bridge* (section 3.1), dans LogRunner dans ses paramètres de
connexion. Les deux la retiennent, vous ne la saisissez donc qu'une fois. Si
vous ne l'avez plus sous la main, une commande sur le Pi l'affiche, aussi
depuis un PC par SSH :

```
cat ~/StyXmtr/PlutoService/schluessel.txt
```

La clé reste la même jusqu'à ce que vous supprimiez le fichier. Le service en
crée alors une nouvelle au démarrage suivant, et chaque PC doit la saisir à
nouveau. C'est ainsi que vous excluez un PC qui ne doit plus y accéder.

Si le service de LogRunner tourne déjà sur le Pi, le script n'en installe pas
un second à côté, car les deux utilisent le même port. Il demande s'il doit
arrêter le service de LogRunner. StyXmtr sur le PC se connecte d'ailleurs tout
aussi bien au service de LogRunner.

#### StyXmtr-Bridge : le Raspberry Pi 5 comme pont vers l'ordinateur de la station

Si l'ADALM-Pluto ou l'un de ses proches parents est monté près de la parabole,
il est en général relié à l'ordinateur de la station par un câble Ethernet.
Avec la StyXmtr-Bridge, StyXmtr permet aussi de faire cette liaison par
WLAN. Le Raspberry Pi 5 se charge alors de tout le traitement du signal et
n'envoie plus à l'ordinateur de la station que la cascade, le spectre et le
son. À 0,768 MS/s, le volume de données tombe ainsi à environ un douzième.
StyXmtr sur l'ordinateur de la station ne sert plus alors qu'à l'affichage, à
la commande et à l'entrée et la sortie audio.

Pour utiliser cette fonction sur le PC, choisissez *Pluto via StyXmtr-Bridge*
(section 3.1). Comme le Pluto et le Raspberry Pi 5 sont reliés directement par
un câble réseau et qu'aucun routeur ne distribue d'adresses, les deux ont
besoin d'une adresse IP fixe. Si votre WLAN utilise la même plage d'adresses
que le Pluto, par exemple tous deux en 192.168.1.x, la prise RJ45 du Pi doit
être réglée pour ne communiquer qu'avec le Pluto. Avec le NetworkManager de
Raspberry Pi OS, cela donne ceci, pour un Pluto en 192.168.1.100 et le Pi en
192.168.1.10 :

```
sudo nmcli con add type ethernet ifname eth0 con-name pluto-koffer \
  ipv4.method manual ipv4.addresses 192.168.1.10/32 \
  ipv4.routes "192.168.1.100/32" ipv4.never-default yes ipv6.method disabled
sudo nmcli con modify "Connexion filaire 1" connection.autoconnect no
sudo nmcli con modify <votre WLAN> 802-11-wireless.powersave 2
```

La deuxième ligne désactive l'ancien profil filaire, qui attend un routeur.
Sur un Raspberry Pi OS en allemand, il s'appelle « Kabelgebundene Verbindung
1 », en anglais « Wired connection 1 ». La troisième ligne coupe l'économie
d'énergie du WLAN, pour que le flux régulier vers le PC ne s'interrompe pas.

Voici ce qui passe sur les liaisons. Nous l'avons mesuré le 19 décembre 2026
avec un Pi 5, un Pluto à 0,768 MS/s et un WLAN dans la bande des 5 GHz avec
un débit de liaison de 540 Mbit/s, pendant 30 à 60 secondes à chaque fois :

| | Réception | Émission |
|---|---|---|
| Câble Pluto → Pi | 25,6 Mbit/s | 25,7 Mbit/s |
| Câble Pi → Pluto | 25,3 Mbit/s | 25,3 Mbit/s |
| WLAN Pi → PC | 2,1 Mbit/s | 1,9 Mbit/s |
| WLAN PC → Pi | 0,13 Mbit/s | 0,4 Mbit/s |
| Pi, les quatre cœurs de CPU ensemble | 16 % | 15 à 21 % |
| StyXmtr sur le PC Windows, par le Pi avec la StyXmtr-Bridge | 16 % d'un cœur de CPU | 17 % d'un cœur de CPU |
| StyXmtr sur le PC Windows, Pluto directement au PC | environ 38 % d'un cœur de CPU | non mesuré |

Sur le câble, rien ne change à l'émission. StyXmtr garde toujours ouvert le
flux d'émission vers le Pluto, en réception il est simplement muet. Par le
WLAN passe environ un douzième des données brutes, car le Pi n'envoie que le
résultat fini. À l'émission, votre micro s'ajoute dans l'autre sens. Même
alors, le Pi est occupé au plus à un cinquième, et le WLAN utilise moins d'un
pour cent de son débit de liaison. Si le WLAN faiblit, par exemple parce que
le Pi se trouve dans un boîtier fermé près de la parabole ou loin du routeur,
la marge reste largement suffisante.

Le pont soulage nettement le PC. En comparaison directe, avec la même
disposition et la balise accrochée sur un PC avec Intel Core i5-13600K,
StyXmtr a eu besoin de 13 % d'un cœur de CPU par le Pi et d'environ 38 % avec
le Pluto directement au PC. Il ne reste donc au PC qu'environ un tiers, car le
Pi calcule alors la balise, QTOC et la balise multimédia. Sur un PC rapide,
cela compte peu ; sur un portable ou un mini-PC, davantage.

Pour les quelque 2 Mbit/s, le WLAN intégré du Pi 5 suffit. Vous n'avez besoin
d'une clé WLAN USB que si la portée ne suffit pas, par exemple parce que le Pi
est dehors, près de la parabole. Choisissez alors une clé dont le pilote est
déjà dans le noyau Linux. Nous avons utilisé une TP-Link Archer T3U Plus (puce
RTL8812BU, pilote `rtw88_8822bu`). Raspberry Pi OS la reconnaît sans logiciel
supplémentaire. Les clés Realtek plus récentes en Wi-Fi 6 ou 7, en revanche,
ne fonctionnent souvent pas encore de façon fiable sous Linux, car leur pilote
USB est encore très jeune.

Restez autant que possible dans la bande des 5 GHz. La montée de QO-100 se
trouve à 2400 MHz, juste sous le canal WLAN 1. Si le Pluto émet avec un
amplificateur à côté du Pi, il peut saturer le récepteur 2,4 GHz de la clé, et
la liaison tombe précisément pendant l'émission. Nous avons constaté autre
chose : la clé TP-Link fonctionnait parfaitement en 5 GHz, mais en 2,4 GHz
elle perdait la connexion au bout de quelques secondes, parce qu'elle y
recevait nettement moins bien. Une clé avec la même puce d'un autre fabricant
a tenu en 2,4 GHz au même endroit. Essayez donc votre clé sur la bande que
vous comptez vraiment utiliser avant d'installer le Pi à la parabole.

Pour désactiver le WLAN intégré, ajoutez cette ligne à la fin de
`/boot/firmware/config.txt` :

```
dtoverlay=disable-wifi
```

Après le redémarrage, la clé s'appelle `wlan0`. Un profil WLAN que vous aviez
créé pour la clé sous `wlan1` doit être basculé sur ce nom. Vérifiez d'abord
que le Pi est joignable par la clé. Sinon, vous ne pourrez plus y accéder
qu'avec un écran et un clavier, ou par la carte SD.

### 2.4 Nouvelle version

Au démarrage, StyXmtr regarde sur GitHub s'il existe une version plus récente.
Si c'est le cas, la barre d'état l'affiche en vert en bas à droite, par
exemple *Nouvelle version 0.7.1b1*. Un clic ouvre *Paramètres > À propos*.

![Paramètres, page À propos. À côté du logo, StyXmtr cherche une nouvelle version.](images/fr/settings_about.png)

Là, **Télécharger** récupère le fichier adapté à votre ordinateur dans votre
dossier de téléchargements. Une barre montre la progression, et **Annuler**
l'interrompt. GitHub indique une somme de contrôle pour chaque fichier, et
StyXmtr s'en sert pour vérifier le téléchargement. Si le fichier arrive
endommagé, StyXmtr le rejette et vous le téléchargez tout simplement à nouveau.

Sous Windows, **Installer** lance le programme d'installation et StyXmtr se
ferme. Le programme d'installation remplace l'ancienne version comme à la
section 2.1, et vos réglages sont conservés.

Sous Linux, c'est-à-dire sur le Pi et sur un PC, **Installer** décompresse
l'archive et StyXmtr se ferme. Ensuite `install.sh` installe la nouvelle
version sans rien demander et la lance. Cela prend quelques secondes. Un
service configuré continue de tourner comme avant. Si la nouvelle version a
besoin d'un paquet système qui manque encore, un terminal s'ouvre avec
l'`install.sh` habituel, et vous y tapez le mot de passe sudo. La version
précédente reste sous `~/Programme/StyxMTR.alt-…` ; `install.sh` supprime les
plus anciennes. Ce qui s'est passé pendant la mise à jour se trouve dans
`~/.cache/styxmtr-update.log`.

Sur le Mac, **Afficher dans le dossier** vous montre le fichier. Vous
l'installez ensuite comme à la section 2.2.

**Vérifier maintenant** interroge GitHub tout de suite. **Voir sur GitHub**
ouvre la page de la nouvelle version, qui indique ce qui a changé. Si vous ne
voulez pas que StyXmtr se connecte à Internet au démarrage, décochez
*Rechercher une nouvelle version au démarrage*. Sans Internet, StyXmtr reste
silencieux. Seul *À propos* signale alors que GitHub était injoignable.


## 3. Premier démarrage

À son premier démarrage, StyXmtr fonctionne avec un **transpondeur simulé**.
Vous voyez les balises de QO-100 et une tonalité, et rien de tout cela ne
vient d'un vrai appareil. Vous pouvez ainsi tout essayer tranquillement.

### 3.1 Connecter le Pluto

Vous créez vos appareils comme **radios** dans *Paramètres > Radio*. Un
clic sur le champ de connexion, dans la barre d'état, y mène directement. Une
seule radio sert à la fois, celle qui est choisie en haut dans la liste.

Le **transpondeur simulé** est toujours là. Il se passe d'appareil, sert à
essayer et ne peut être ni modifié ni supprimé. Si vous utilisiez déjà StyXmtr,
vous retrouvez votre Pluto avec toutes ses valeurs comme radio prête à
l'emploi, de même qu'une StyXmtr-Bridge déjà configurée.

* **Nouveau** crée une radio. Elle démarre avec −20 dBm de puissance maximale
  et sans étalonnage.
* **Copier** reprend tout de la radio choisie, sauf l'étalonnage et la
  correction d'horloge, qui ne valent que pour un appareil précis.
* **Supprimer** retire la radio choisie aussitôt, sans demander.

Chaque radio comporte :

* **Nom** : à votre guise. Si le champ reste vide, StyXmtr prend le modèle et
  l'adresse.
* **Modèle** : ADALM-Pluto, Pluto Plus, LibreSDR, RTL-SDR ou Airspy HF+
  Discovery (voir plus bas).
* **Type** : émetteur ou récepteur. Avec un récepteur, StyXmtr n'émet jamais,
  même si l'appareil le pouvait. Tout ce qui ne sert qu'à émettre disparaît
  alors : le groupe d'émission, les instruments TX, Split et XIT, les sections
  Audio, Transmit et Voice-Keyer, le réglage du microphone, les colonnes d'envoi
  de HamDRM et d'ALT-Modem et, dans les réglages, par exemple la puissance
  maximale, la pédale et le manipulateur CW. Les touches du contrôleur MIDI et de
  la console qui feraient émettre ne font rien. Vos affectations et vos colonnes
  restent enregistrées et reviennent avec le prochain émetteur.
* **Fréquences** : ce que l'appareil doit recevoir, entre 70 et 6000 MHz. Elles
  valent à l'appareil, donc derrière le convertisseur : avec un LNB courant,
  QO-100 arrive à environ 740 MHz. Elles ne débloquent aucune plage d'émission
  supplémentaire.
  Le choix de bande ne propose que les bandes comprises. Vous pouvez émettre
  sur 2 m, 70 cm, 23 cm, 13 cm et QO-100. Les autres bandes amateurs, de 2200 m
  à 6 cm, sont en réception seule. Entre les bandes s'affiche *Band ---*.
* **Connexion** et **Adresse** : en *USB*, le Pluto se présente comme un
  périphérique réseau, en général à `ip:192.168.2.1`. Sur câble réseau
  (*Ethernet*), il a l'adresse que lui donne votre routeur. Vous pouvez omettre
  le « ip: » devant. *StyXmtr-Bridge* est le Pi près de la parabole, avec son
  adresse (`plutopi.local` ou par exemple `192.168.1.50:52100`) et la clé du
  fichier `~/StyXmtr/PlutoService/schluessel.txt` sur le Pi. *Appareil* indique
  alors où la Bridge trouve le Pluto.
* **Mode** : *Duplex* ou *Simplex*. En duplex, vous vous entendez via le satellite
  pendant que vous émettez sur QO-100. En simplex, la réception se tait pendant
  l'émission, la cascade et le S-mètre s'arrêtent, les récepteurs mémoire aussi.
  C'est utile quand votre station ne peut rien recevoir pendant l'émission.
  L'appareil continue de fonctionner dans les deux sens, le simplex ne remplace
  donc pas une commutation d'antenne. StyXmtr continue de suivre la balise.
  L'autotest de HamDRM et d'ALT-Modem et le réglage TX ont besoin du duplex.
* **Sortie PTT** : ce qui commande l'amplificateur, voir plus bas.

StyXmtr retient aussi pour chaque radio : fréquence du VFO, mode, une largeur de
filtre réglée à la main, correction d'horloge, fréquence d'échantillonnage,
puissance maximale, puissance et puissance de Tune, tampon d'émission, mode 2R2T
et antennes, étalonnage, gain HF, HW AGC, convertisseurs, offsets, correction par
balise, niveau sans balise et relais USB. Tout le reste vaut pour toutes les
radios.

Quand vous changez de radio, StyXmtr ferme la connexion et attend *Connecter*.
Le VFO revient ensuite à la dernière fréquence utilisée avec cette radio, dans
le même mode. La première fois, une nouvelle radio reprend la fréquence et le
mode de la précédente. Si elle ne peut pas recevoir cette fréquence, le VFO
commence au début de sa plage. Pendant l'émission, le changement est bloqué. Le
type, les fréquences et la connexion se modifient une fois déconnecté.

*Connecter* ouvre l'appareil. Une fois connecté, le bouton devient
*Déconnecter* et ferme la connexion. C'est plus rapide avec **Connect**, à
gauche dans la barre d'état, qui devient **Disconnect** une fois connecté.
StyXmtr retient la dernière radio utilisée et repart avec elle au démarrage
suivant.

#### La sortie PTT de la radio

Avec *Firmware*, le Pluto commute lui-même sa sortie PTT dès que StyXmtr émet. C'est
le cas du firmware PlutoDVB2, par exemple. Le Pluto Plus propose en plus *MIO0
(Pluto Plus)* : StyXmtr commute alors directement l'optocoupleur de l'appareil. Cela
ne marche que par le réseau, avec une connexion chiffrée (SSH) et une clé au lieu
d'un mot de passe. Vous la préparez une seule fois :

1. Créer une clé sans mot de passe : `ssh-keygen -t ecdsa -f pluto_ecdsa`. Les deux
   fichiers vont dans le dossier `.ssh` de votre dossier utilisateur. Il faut de
   l'ECDSA, le Pluto ne connaît pas Ed25519.
2. Se connecter avec `ssh root@` et l'adresse du Pluto, puis y inscrire le contenu
   de `pluto_ecdsa.pub` : `mkdir -p /root/.ssh`, puis
   `echo 'contenu du fichier' >> /root/.ssh/authorized_keys`.
3. Lancer `device_persistent_keys` sur le Pluto. Sinon, la clé disparaît au prochain
   redémarrage du Pluto.

Avec la StyXmtr-Bridge, la clé va sur le Pi, car c'est lui qui commute.

*Tester la PTT* active la sortie une demi-seconde, sans HF. Un amplificateur raccordé
passe alors en émission. Le test ne marche que sans connexion, et pas via la Bridge.
Si StyXmtr n'atteint pas la sortie, il n'émet pas et indique la raison.

Les relais USB commutent en plus de ce réglage. Ils se trouvent sous **Commande IO**.

#### Une clé RTL-SDR comme récepteur

Une clé avec RTL2832 peut aussi servir de radio. Créez une radio avec
**Nouveau** et choisissez le modèle **RTL-SDR**. La clé ne fait que recevoir, le
type est donc fixé. Comme adresse, `rtl:0` désigne la première clé et `rtl:1` la
deuxième. Si vous en avez plusieurs, prenez plutôt le numéro de série, par
exemple `rtl:00000001`. StyXmtr retrouve ainsi la même clé sur un autre port.

StyXmtr parle à la clé par la bibliothèque librtlsdr, qui n'est pas fournie :

* **Windows** : placez `rtlsdr.dll` (64 bits) et `libusb-1.0.dll` dans le dossier
  `StyXmtr\RTL` de votre dossier utilisateur. La clé a aussi besoin du pilote
  WinUSB, que le programme Zadig installe.
* **Raspberry Pi et Linux** : le paquet `librtlsdr2`, sur les systèmes plus
  anciens `librtlsdr0`.
* **Mac** : `brew install librtlsdr`.

La clé peut aussi être branchée à l'ordinateur de la StyXmtr-Bridge, par exemple
au Raspberry Pi. Choisissez alors *StyXmtr-Bridge* comme **Connexion**.
L'adresse et la clé d'accès sont celles de la Bridge, et *Appareil* contient la
clé RTL-SDR, par exemple `rtl:0`. Dans ce cas, la bibliothèque librtlsdr doit se
trouver sur l'ordinateur de la Bridge. Si un Pluto y est aussi branché, créez
pour lui une radio à part et changez avec la sélection.

Voici ce qui change par rapport au Pluto :

* Les fréquences vont de 24 à 1766 MHz. C'est la portée des tuners R820T et
  R828D, d'autres clés font moins. QO-100 fonctionne avec un LNB courant.
* Les fréquences d'échantillonnage sont 0,768, 1,344 et 2,304 MS/s. Lors d'un
  essai, davantage n'arrivait pas en entier.
* StyXmtr écrit la correction de l'horloge à chaque connexion, car la clé
  l'oublie. Les clés simples s'écartent souvent de quelques dizaines de ppm.
* Le gain RF avance par les pas du tuner.
* Sous Windows, la clé reste occupée après *Déconnecter* jusqu'à ce que vous
  quittiez StyXmtr. Un autre programme ne peut l'utiliser qu'ensuite.
* Sans balise, le S-mètre n'est qu'indicatif. Sa référence vient du Pluto.
  Réglez-le avec un signal connu sous **Niveau sans balise**.

Si vous choisissez le modèle RTL-SDR pour un Pluto existant, StyXmtr garde son
adresse et ses valeurs et les rétablit dès que vous revenez au modèle précédent.
Le type reste alors sur récepteur jusqu'à ce que vous le changiez.

**Attention :** débranchez l'antenne de la clé quand vous émettez à proximité
avec un autre appareil. Trop de puissance détruit son entrée.

#### Un Airspy HF+ Discovery comme récepteur

Pour les ondes courtes et en dessous, un Airspy HF+ Discovery convient bien.
Créez une radio avec **Nouveau** et choisissez le modèle **Airspy HF+
Discovery**. Lui aussi ne fait que recevoir et se branche toujours en USB.
L'adresse `airspyhf:0` désigne le premier. Si vous en avez plusieurs, prenez le
numéro de série.

StyXmtr lui parle par la bibliothèque libairspyhf, qui n'est pas fournie :

* **Windows** : placez `airspyhf.dll` (64 bits) et les DLL qui l'accompagnent
  (`libusb-1.0.dll` et `pthreadVC2.dll`) dans le dossier `StyXmtr\AIRSPY` de
  votre dossier utilisateur.
* **Raspberry Pi et Linux** : le paquet `libairspyhf1`.
* **Mac** : `brew install airspyhf`.

Ce qui change par rapport au Pluto :

* Il reçoit de 0,5 kHz à 31 MHz et de 60 à 260 MHz. Rien entre les deux ni
  au-dessus, pas même QO-100 avec un LNB courant.
  Si vous tournez le VFO dans ce trou, il saute de l'autre côté. StyXmtr refuse
  une fréquence saisie à l'intérieur.
* La fréquence d'échantillonnage est toujours de 0,768 MS/s.
* Il est étalonné en usine. Votre correction d'horloge s'ajoute à la valeur
  d'usine, StyXmtr ne change rien durablement dans l'appareil.
* Le gain HF avance par pas de 6 dB, le plus haut met le préamplificateur en
  marche.
* Jusqu'à 30 MHz, S9 vaut −73 dBm. La référence vient du Pluto et n'est ici
  qu'indicative. Réglez-la avec un signal connu sous **Niveau sans balise**.

Débranchez aussi son antenne quand vous émettez à proximité.

### 3.2 La configuration

Si LogRunner a déjà une configuration du Pluto
(`~/LogRunner/plutotrx/AdalmPluto.json`), StyXmtr lit ses valeurs : LNB,
fréquence d'échantillonnage, gain, puissance d'émission, etc. StyXmtr n'écrit
jamais dans ce fichier. Vous indiquez votre propre fichier avec
`--config <fichier.json>`.

StyXmtr enregistre vos propres réglages dans un fichier de votre dossier
utilisateur : `~/StyXmtr/StyXmtr.ini`, sous Windows
`C:\Users\<nom>\StyXmtr\StyXmtr.ini`. On y trouve la fréquence, le mode, les
presets de l'égaliseur, la dernière connexion et tout ce que vous réglez dans
StyXmtr. Vous pouvez sauvegarder ce fichier, le copier sur un autre ordinateur
ou le supprimer pour repartir de zéro, StyXmtr étant fermé. À chaque démarrage, StyXmtr dépose à côté une sauvegarde `StyXmtr.ini.bak`. Si des réglages se perdent, fermez StyXmtr et renommez la sauvegarde en `StyXmtr.ini`. Si au démarrage le fichier a moins de la moitié des entrées de la sauvegarde, l'ancienne sauvegarde reste telle quelle. StyXmtr n'utilise pas le registre.
*Paramètres > À propos* indique où tout se trouve.

### 3.3 Autoriser l'émission

L'émission est autorisée d'origine. Si vous voulez la bloquer, par exemple
pour une démonstration, lancez StyXmtr avec `--no-tx` :

```
styxmtr --no-tx
```

La puissance maximale d'émission de StyXmtr se règle avec *Puissance maximale*
dans *Paramètres > Radio* (chapitre 10). Si le Pluto est connecté,
StyXmtr se reconnecte brièvement après une modification, jamais au milieu d'une
émission. Sur QO-100, la règle est simple : votre signal doit arriver plus
faible que la balise. Commencez bas et montez progressivement.


## 4. La fenêtre principale en un coup d'œil

À gauche se trouve la grande cascade, avec l'affichage de fréquence en
dessous. Plus bas s'ouvrent les sections dont vous avez besoin, par exemple
*Détail* ou *Audio*. À droite se trouve la barre latérale avec les
instruments, la bande et le mode, le VFO, le volume et le PTT. Tout en bas se
trouve la barre d'état.

![La fenêtre principale sur QO-100 en thème clair. La balise est accrochée, l'échelle est en S.](images/fr/main_qo100.png)

### 4.1 La barre latérale

![Le panneau latéral avec instruments, bande, VFO, volume et PTT.](images/fr/sidebar.png)

Le bouton **<** en haut à droite, au-dessus du bandscope, replie la barre latérale. La cascade prend alors toute la largeur de la fenêtre et le bouton affiche **>**. Un clic dessus fait revenir la barre latérale. StyXmtr retient si elle est ouverte. Sans la barre latérale, le bouton PTT disparaît aussi ; vous pouvez toujours émettre avec la touche ^ et par les autres voies de PTT. Tant que la barre latérale est repliée, StyXmtr affiche les instruments en haut à droite du spectre : le groupe RX en réception, le groupe TX en émission, sans le groupe État. Les barres suivent le style d'indicateurs que vous avez choisi (paragraphe 4.2).

Tout en haut se trouvent les **Instruments** (paragraphe 4.2). En dessous,
quatre listes servent pour la bande, le mode, le filtre et le NR. Elles n'ont
pas de titre : chaque valeur dit à quoi elle sert, *Band 13cm/3cm*,
*Mode USB*, *Filter FIL 2*, *NR Off*. Si votre Pluto a deux entrées et deux
sorties (firmware `2r2t`), *ANT RX1/RX2* se trouve au-dessus de Band et
*ANT TX1/TX2* au-dessus de Mode (paragraphes 5.5 et 7.2). Les deux n'apparaissent qu'avec le **mode 2R2T** activé dans *Paramètres > Radio*.
En dessous se trouvent **Auto notch** et **HW AGC**, puis le **Squelch**
(paragraphe 5.7).
Vient ensuite un champ pour la fréquence, avec l'unité à côté (Hz, kHz ou
MHz) : saisissez la fréquence et appuyez sur Entrée. Vous pouvez grouper les
milliers par des espaces, comme sur le grand affichage, par exemple
`10 489 750` en kHz, ou par des points. Une unité tapée à la fin (`145,5 MHz`, `145500k`) prime
sur la liste. Points et virgules ne sont pas nécessaires : si l'unité choisie ne
donne aucune fréquence que StyXmtr reçoit, le champ prend celle qui convient.
`144` devient 144 MHz, `144300` 144,300 MHz, `10489750` 10489,750 MHz. Suivent les boutons du
VFO avec RIT, XIT, Auto-VFO et Auto-RIT (chapitre 6), puis les touches **AF-Set 1** et **AF-Set 2** (les jeux AF), en dessous le **Volume**, intitulé *AF*, et **MIC**, et tout en bas AF Mute et Mic Mute.

Un jeu AF est une paire haut-parleur et microphone, par exemple le casque, ou le
micro de table avec les haut-parleurs du PC. Les appareils de chaque jeu se
choisissent dans *Paramètres > Audio* (chapitre 10). Un clic sur la touche
bascule aussitôt, et la touche du jeu actif est mise en évidence. Au survol de
la souris, elle indique ses appareils. Le volume et tout ce qui se trouve dans
la section Audio changent avec le jeu (paragraphe 7.3). **MIC** est le gain du
microphone de la section Audio, ici une seconde fois à portée de main.

Vous choisissez les modes que propose la liste **Mode** sous
*Paramètres > Apparence* (chapitre 10).

Quatre boutons basculent rapidement. **AF Mute** coupe le son de réception. En
USB-D, LSB-D, CW-D et CW-R-D, le bouton est verrouillé, car le programme y reçoit
toujours la réception.
**Mic Mute** coupe le microphone : StyXmtr émet alors du silence, et la VOX ne
déclenche pas. **VOX** et **Roger beep** activent et désactivent ces deux
fonctions. Avec la VOX, il n'y a pas de roger beep. **Roger beep** active le
type choisi en dernier dans la section Audio : la tonalité Quindar ou la CW ID.
Le bouton porte le nom de ce type : **Roger beep** pour la tonalité Quindar,
**CW ID** pour la CW ID.

Au-dessus, sous le titre Transmit, **PWR** règle la puissance d'émission, sur la
même échelle que la puissance TX-Tune (paragraphe 7.1). Juste à côté, vous voyez
combien de dBm cela donne. Ce que vaut 100 % est fixé par la puissance maximale
dans *Paramètres > Radio* (chapitre 10). PWR poussé tout à droite, vous
y lisez la puissance maximale en dBm. Si vous modifiez la puissance maximale
pendant une émission, StyXmtr se reconnecte dès que l'émission est terminée.

Le grand bouton **PTT** bascule entre réception et émission et devient rouge
pendant l'émission. En dessous se trouvent les boutons des sections, en deux
groupes l'un sous l'autre, chacun trié par ordre alphabétique. La
**rangée de panneaux 1** regroupe les affichages Beacon sync, Detail, MM beacon
et S-Plot, la **rangée de panneaux 2** tout ce qui va d'Audio à Voice-Keyer. Un
clic ouvre une section, un second la referme. Dans Def#2 et Def#3, les deux
rangées se trouvent à la place en barres au-dessus des sections (paragraphe 4.5).

Tous les boutons et les valeurs des listes de la fenêtre principale sont les
mêmes dans toutes les langues, en anglais. Un ami qui utilise StyXmtr en
allemand voit les mêmes boutons que vous. Les titres, libellés, indications et
la boîte *Paramètres* suivent la langue choisie. Le tableau du paragraphe 4.4
indique quel bouton ouvre quelle section.

Si la fenêtre devient étroite, la grande fréquence passe au-dessus des
réglages de la cascade. Ainsi tout tient sur un écran de 1280 pixels de
large si vous repliez la colonne Memory au bord gauche. Dépliée, StyXmtr
a besoin d'un peu moins de 1600 pixels.

### 4.2 Instruments

Les instruments forment trois groupes. **RX** pour la réception : AF, Niveau,
S et S/N. **TX** pour l'émission : ALC, MIC, PO et PTT. **État** pour le
Pluto : Balise, FPGA et RF. Le titre **Instruments** se trouve au-dessus du
grand bandscope, à la hauteur de la première rangée de repères de mémoire.

**S** indique la force du signal. Sur QO-100, StyXmtr l'étalonne sur la
balise : la balise vaut S9, mesurée comme sa puissance répartie uniformément
sur ses 800 Hz. S9 reste donc stable, même quand la trace de la balise pulse au
rythme de ses données. Un signal BLU aussi fort que la balise affiche environ
S9, une porteuse de même puissance nettement plus. Si vous réglez l'unité sur
dBm ou dBµV, StyXmtr assimile la balise à −93 dBm. Ces valeurs sont une échelle
liée à la balise, pas un niveau mesuré à l'entrée. Sur 2 m, 70 cm, 23 cm et
13 cm, S9 = −93 dBm selon l'IARU Région 1, il s'agit d'une porteuse non
modulée à l'entrée. StyXmtr y estime le niveau à partir du gain RF, voir le
chapitre 10. **S/N** est le rapport signal/bruit dans le
filtre. Plus exactement c'est (S+N)/N, le signal et le bruit ensemble face au bruit seul : un endroit libre affiche donc environ 0 dB. L'affichage fait la moyenne sur 0,3 s et ne descend jamais sous 0,0 dB, car une valeur plus basse ne serait que la fluctuation du bruit. Après la calibration, la référence de bruit suit le gain RF, vous pouvez donc encore le modifier ensuite. La largeur du filtre (FIL 0 à FIL 3) compte aussi, car StyXmtr ramène la référence de bruit à la bande passante de bruit du filtre choisi. Un signal étroit comme une balise ou une porteuse CW affiche donc plus de S/N avec un filtre étroit, tout comme il s'entend aussi plus nettement. Ne comparez donc que des valeurs mesurées avec le même filtre. Pendant l'émission, **PO** indique la puissance crête en sortie du Pluto en dBm et **ALC** la
régulation qui protège l'émetteur de la surmodulation. PO se trouve 6 dB sous la puissance réglée : à 0 dBm avec Tune et le sinus, PO affiche −6 dBm. Ce n'est pas une erreur. La puissance réglée vaut pour des échantillons d'émission à pleine échelle (0 dBFS), mais StyXmtr ne les pousse que jusqu'à −6 dBFS et garde cette réserve contre la surmodulation. PO calcule la puissance à partir du réglage et de la crête des échantillons d'émission ; il montre donc ce que le Pluto fournit réellement. Un wattmètre en sortie devrait lui aussi indiquer environ 6 dB de moins. **RF** et **FPGA**
sont des températures à l'intérieur du Pluto, en °C. S'il chauffe l'été près
de la parabole, vous le voyez d'abord ici.

**PTT** montre le temps qui reste avant la minuterie PTT (section 10). En
réception la barre est pleine, en émission elle rétrécit vers la gauche. Vert
signifie qu'il reste au moins la moitié, jaune moins de la moitié, rouge les
5 derniers pour cent. Si la minuterie PTT vaut 0, la barre n'apparaît pas.

**MIC** indique le niveau du microphone ou du son d'émission, **AF** le son de
réception sur la carte son. Pour les deux, 0 dB = −18 dBFS. dBFS signifie
« décibels sous la pleine échelle » : 0 dBFS est la valeur la plus forte que
le système peut représenter, et tout ce qui est en dessous est négatif.
**Niveau** indique le niveau de réception dans le filtre de canal, avant
l'intervention de la régulation. **Balise** indique par un point de couleur
si la correction par balise fonctionne.

Sous Paramètres > Apparence, vous choisissez l'aspect des instruments.
**Instruments** offre deux cases, à cocher seules ou ensemble. En sortie
d'usine, les deux sont décochées et tous les groupes restent sans titre. *Noms
de groupe* place RX, TX et État au-dessus, alignés à gauche. Avec *Alternance
RX/TX*, vous ne voyez que RX en réception et que TX en émission ; État reste
toujours. L'emplacement a la hauteur du plus grand des deux groupes, pour que
rien ne saute en dessous. Avec les deux cases cochées, le groupe affiché garde
son nom. **Indicateurs de niveau** vaut pour toutes les barres, le
vumètre d'Audio compris. *Segments* divise toutes les barres de la même façon, en cases étroites de 4 px. *Continue* montre les zones de couleur sans division comme fond, et un seul trait y suit le niveau. *Barre* a le même fond, mais le remplit en clair de 0 jusqu'au niveau, sans trous. **Inertie des indicateurs** calme les
barres. *Aucune* affiche chaque mesure aussitôt ; c'est le réglage d'usine.
*Moyenne* monte aussitôt et redescend en 300 ms environ, à peu près comme un
vumètre. *Forte* monte en 100 ms environ et redescend en 1,5 s environ. Le
repère de crête suit toujours la vraie valeur. PTT, RF et FPGA n'ont pas
d'inertie.

### 4.3 La barre d'état

Tout à gauche se trouve la radio utilisée. Un clic dessus ouvre la page *Radio*
des paramètres. Si le nom est trop long, la souris l'affiche en entier. À côté
se trouvent deux boutons. **Connect** ouvre la connexion réglée dans *Radio*. Une fois ouverte, le bouton devient
**Disconnect** et la ferme ; une émission en cours s'arrête. À côté,
**Settings** ouvre les paramètres.

Vient ensuite la connexion avec un point : vert signifie ouverte,
jaune « en cours d'ouverture », gris fermée. Un clic dessus ouvre *Radio*. Viennent ensuite la fréquence et le mode. Pendant l'émission, un
**On Air** rouge s'y affiche.

Vient ensuite le flux de données : la fréquence d'échantillonnage, les blocs
perdus et les coupures du son. Si ces chiffres augmentent, quelque chose
coince entre le Pluto et l'ordinateur. Suivent l'état de la balise et les
messages d'erreur. Si StyXmtr refuse d'émettre, la raison s'y affiche aussi,
par exemple que la fréquence tombe sur une balise. Tout à droite apparaissent
*Nouvelle version*, s'il y en a une, et **Exit** en plein écran.

### 4.4 Les sections

| Section | Bouton | Contenu | Paragraphe |
|---|---|---|---|
| Audio | Audio | microphone, égaliseur, VOX, coupure RX, roger beep, CW ID | 7.3 |
| Balise MM | MM beacon | balise multimédia | 8.3 |
| Bandscope | Bandscope | résolution, vitesse, fonction de fenêtrage, couleurs, zoom, pics | 5.3 |
| CW Decoder | CW Decoder | écrire la CW reçue sous forme de texte | 5.9 |
| Détail | Detail | spectre et cascade autour du VFO et du son | 5.4 |
| Émission | Transmit | puissance, compresseur, bande passante | 7.2 |
| FreeDV | FreeDV | RADE V1 et V2 | 7.6 |
| HamDRM | HamDRM | émettre et recevoir des images numériques et de petits fichiers | 7.8 |
| ALT-Modem | ALT-Modem | échanger des images et de petits fichiers plus vite ou avec moins de signal, entre StyXmtr seulement | 7.9 |
| Memory | Memory | touches mémoire | 6.4 |
| Réception | Receive | HW AGC, gain HF, filtre, NR, notch, excursion FM | 5.5 |
| Recording | Recording | enregistrer la réception, émettre des enregistrements, enregistrer et lire l'I/Q | 7.7 |
| S-Plot | S-Plot | évolution de la force du signal | 5.6 |
| Synchro balise | Beacon sync | balise centrale, écart, état | 8.1 |
| Transcription | Transcription | transcrire et traduire la réception | 5.8 |
| Tune | Tune | aide au réglage | 7.1 |
| Voice-Keyer | Voice-Keyer | huit mémoires vocales | 7.5 |

Synchro balise, Détail, Balise MM et Courbe du S-mètre forment la **rangée de
panneaux 1**, toutes les autres la **rangée de panneaux 2**. Synchro balise et
Balise MM n'apparaissent que lorsque StyXmtr travaille sur QO-100, FreeDV seulement avec la bibliothèque RADE. StyXmtr retient quelles
sections étaient ouvertes.

### 4.5 Deux formes de base

Sous *Paramètres > Apparence*, vous choisissez comment les sections sous la
cascade sont disposées. Def#1 a une forme de base, Def#2 et Def#3 l'autre. Un layout propre reprend la forme de base du layout à partir duquel vous l'avez enregistré.

Dans **Def#1**, toutes les sections sont les unes sous les autres,
et toute la fenêtre défile. Chaque bouton sous PTT allume et
éteint sa section indépendamment, autant à la fois que vous voulez.

Def#2 est celui par défaut sur une nouvelle installation. **Def#2** et
**Def#3** partagent la zone sous la cascade en deux parties :

* **En haut la rangée de panneaux 1, les affichages :** Synchro balise, Détail, Balise MM et Courbe du S-mètre. D'usine, un seul est visible à la fois. Un clic sur un autre bouton change d'affichage, un second clic sur le même le ferme. Les quatre ont alors la même hauteur, rien ne saute quand vous changez. Sans la coche **Rangée de panneaux 1 : Un seul panneau à la fois**, plusieurs affichages se placent les uns sous les autres, chacun aussi haut que son contenu l'exige.
* **En dessous la rangée de panneaux 2, les commandes :** ALT-Modem, Audio, Bandscope, CW Decoder, Réception, FreeDV, HamDRM, Memory, Recording,
  Émission, Transcription, Tune, User-Btn et Voice-Keyer, autant à la fois que vous voulez (ou un seul,
  voir **Un seul panneau à la fois** au chapitre 10). Cette
  partie remplit le reste de la fenêtre et défile seule. Sa barre de boutons
  reste en place. Chaque section n'est haute que de ce dont son contenu a
  besoin.

Dans Def#2 et Def#3, les boutons ne sont pas sous PTT mais en barre juste
au-dessus de leur partie. La
cascade et l'affichage restent ainsi en place
pendant que vous parcourez les commandes.

Si la fenêtre est trop basse pour cela, elle s'agrandit d'elle-même. Quand
vous ouvrez un affichage en haut, StyXmtr étire la fenêtre vers le bas jusqu'à
ce que l'affichage, la barre de boutons de la rangée de panneaux 2 et une partie des
commandes en dessous y tiennent. Quand vous ouvrez une zone en bas, la fenêtre
devient assez haute pour la montrer en entier. Elle ne dépasse jamais la
hauteur de l'écran et ne rapetisse pas quand vous fermez quelque chose.
Agrandie ou en plein écran, la taille reste telle quelle.


## 5. Recevoir

### 5.1 La grande cascade

La courbe du haut montre le spectre, et la cascade défile en dessous.

Un clic accorde sur cette fréquence, et la ligne rouge indique la fréquence
de réception. La molette de la souris déplace le VFO d'un pas. Cela marche
aussi avec la Magic Mouse et le trackpad : un cran, un pas.

Vous pouvez aussi **faire glisser** la ligne rouge. Au-dessus d'elle, le pointeur
devient une double flèche horizontale. Maintenez le bouton gauche de la souris
enfoncé : la ligne suit le pointeur jusqu'à ce que vous relâchiez, et le son suit
aussi. La fréquence se cale sur le pas d'accord, c'est-à-dire sur le chiffre
souligné du grand affichage de fréquence. Sans zoom, chaque pixel couvre quelques
centaines de hertz. Pour les derniers hertz, zoomez ou utilisez la molette.

En mode CENT, la ligne ne peut pas être déplacée, car l'image y suit le VFO. Elle
reste aussi en place en émission et en RADE. Si une émission commence pendant le
déplacement, le VFO reste là où il se trouve à ce moment.

Au-dessus de la cascade, une bande montre les annonces DX de la balise
multimédia et vos touches mémoire occupées, chacune au-dessus de sa
fréquence. De chaque étiquette, une ligne pointillée descend verticalement
dans la cascade, aussi depuis le repère *FreeDV* (section 7.6). Le nombre de lignes de cette bande se règle dans *Paramètres >
Apparence*.

Sous la cascade, une bande colorée montre le **plan de bande** : sur QO-100
celui du transpondeur bande étroite, sur 2 m, 70 cm, 23 cm et 13 cm le plan
de bande du DARC pour la Région 1 de l'IARU. Il montre où se trouvent la CW,
la BLU, le numérique, les balises, la FM, les relais et les satellites.

**Mode Follow Bandplan**, sous *Paramètres > Apparence*, règle le mode selon le plan de
bande. D'origine, la case n'est pas cochée. Cochez-la, et StyXmtr change de mode dès que
le VFO s'arrête dans un autre segment :

| Segment | Mode |
|---|---|
| CW et balises | CW |
| Numérique sur QO-100, MGM sur 2 m | USB-D |
| SSB | USB |
| FM et relais, ainsi que DIGI sur 2 m (packet radio et APRS) | N-FM |
| MIX, SAT, ATV, DATV, LINK/DV, sur QO-100 la balise centrale et la balise supérieure | reste tel quel |

Si vous choisissez ensuite un autre mode à la main, il vaut jusqu'au segment suivant. Ce
qui convient déjà reste aussi, par exemple CW-R dans le segment CW ou RADE V2 dans le
segment numérique. Les touches de mémoire, les récepteurs de mémoire et les étiquettes de
fréquence apportent leur propre mode, qui a priorité. Il en va de même pour WSJT-X et les
autres programmes qui accordent par rigctld ou TCI dans un mode de données. Rien ne
change pendant l'émission. Sur les bandes sans plan de bande affiché, comme les ondes
courtes, la case n'a aucun effet.

Au-dessus de la cascade se trouvent aussi des repères verts, les repères
de fréquence. À l'origine, il y en a cinq sur QO-100 : **WSJT-X** sur
10489,540 MHz, **FreeDV** sur 10489,640 MHz, **HamDRM** sur 10489,630 MHz,
**BC** pour Broadcast sur 10489,855 MHz et **EM** pour Emergency, le trafic
d'urgence, sur 10489,860 MHz. Au survol de la souris, StyXmtr affiche la
fréquence et la description. Un clic s'y accorde et règle aussi le mode,
le filtre et la NR. À l'origine, WSJT-X et HamDRM passent en USB-D, FreeDV en
RADE V2, BC et EM en USB avec FIL 1 et NR OM-LSA. Sous *Paramètres > Repères fréq.*, vous choisissez les repères visibles et ajoutez les vôtres
(section 10).

Quand la balise est accrochée, StyXmtr n'émet nulle part entre 10489,745 et
10489,755 MHz. Cette plage appartient à la balise centrale. Si vous vous y
accordez et appuyez sur le PTT, StyXmtr refuse et donne la raison dans la
barre d'état. Avant l'accrochage, seule la balise elle-même est bloquée.

La cascade reste sombre même dans le thème clair. Sur fond clair, les
signaux faibles disparaissent.

### 5.2 Plage et couleurs

Sous la cascade, vous réglez ce qu'elle montre. En **mode FIX**, elle montre
une plage fixe que vous choisissez avec *Edge 1* à *Edge 7*. Sur une bande
directe, FIX montre toute la fenêtre que le Pluto échantillonne. En **mode
CENT**, la plage suit le VFO. Vous choisissez sa largeur dans *Span*, de
±2,5 kHz à ±1 MHz. Seul ce que permet la **fréquence
d'échantillonnage** est proposé : jusqu'à ±250 kHz à 0,768 MS/s, ±500 kHz à
1,344 MS/s, ±750 kHz à 2,304 MS/s et ±1 MHz à 3,072 MS/s. Si vous baissez la
fréquence, StyXmtr prend la plage la plus large qui tient encore et revient à
votre choix avec la fréquence plus élevée.

En mode FIX, vous pouvez aussi **zoomer** dans la liste *Mode* : *FIX x2* à
*FIX x16* passent en FIX avec ce niveau de zoom, *FIX (fixed edges)* seul vaut 1x.
Seuls les niveaux qui laissent une vue d'au moins 5 kHz sont proposés. Le Bandscope ne montre alors qu'une partie de la plage fixe,
un quart à *4x*. Une barre horizontale apparaît en bas du Bandscope, juste
au-dessus du plan de bande. Son curseur indique la partie que vous voyez.
Faites-le glisser, cliquez à côté ou tournez la molette au-dessus de la barre,
et la vue se déplace. Un double clic sur la barre ramène la vue sur le VFO. Tant que vous faites glisser le curseur, StyXmtr
calcule l'image en grossier (*coarse*) pour qu'elle suive plus vite. Quand vous
relâchez, votre résolution s'applique de nouveau. À un nouveau niveau de
zoom, la cascade repart de zéro.

En CENT et en zoom, le Bandscope affiche aussi le filtre de réception, comme la
vue de détail : une zone claire avec deux bords rouges en tirets. En FIX 1x,
seule la ligne du VFO apparaît, car le filtre ne ferait que quelques pixels de
large.

![Zoom 8x sur QO-100. La barre en bas du Bandscope montre où se trouve la vue. Le VFO est hors champ à droite, la flèche au bord le signale.](images/fr/main_zoom.png)

La molette au-dessus du Bandscope accorde toujours le VFO. Le VFO peut sortir
de la vue, et la vue ne le suit pas. Une flèche au bord gauche ou droit indique
alors de quel côté se trouve le VFO. Pour vous accorder sur une fréquence de la
vue, cliquez dessus comme d'habitude.

Les boutons de VFO *VFO A*, *VFO B*, *A = B*, *B = A* et *A ⇄ B* font autrement :
ils sautent sur une autre fréquence. Si elle se trouve hors de la vue, la vue
saute avec elle et place le VFO au milieu, autant que les bords le permettent.
Si elle se trouve dans la vue, la vue reste où elle est. Les touches mémoire
*M1*, *M2* et ainsi de suite font de même, aussi quand vous les rappelez par
MIDI ou rigctld.

Le zoom affine aussi la résolution. StyXmtr recalcule le spectre pour la vue, et
à *16x* les points de fréquence sont seize fois plus serrés. Vous séparez ainsi
des signaux qui, sans zoom, se fondent en un seul trait. Comme chaque point
couvre moins de bande passante, il capte aussi moins de bruit, environ 12 dB de
moins à *16x*. StyXmtr compense : le bruit reste à sa hauteur quand vous zoomez,
et l'échelle S se décale avec lui. Un signal garde sa valeur S et se détache
plus nettement du bruit. Le *Niveau réf.* conserve votre réglage.

**Niveau réf.** et **Plage** commandent les couleurs. Le niveau de référence
fixe le point où l'image s'éclaircit, la plage le nombre de dB couverts par
l'échelle de couleurs. Cela fonctionne comme la luminosité et le contraste
d'un écran.

La **ligne S9** du spectre se saisit à la souris. Au-dessus d'elle, le
pointeur devient une double flèche verticale. Tirez la ligne vers le haut et
l'affichage s'étire : le bord inférieur avec le bruit reste en place, et la
zone entre le bruit et S9 gagne de la hauteur. Tirée vers le bas, elle se
resserre. StyXmtr règle le niveau réf. et la plage pour que S9 se trouve sous
le pointeur, et les deux curseurs suivent. Avec Maj enfoncée, vous déplacez
seulement l'échelle ; la plage reste. Un double-clic sur la ligne remet les
deux à 0 dB et 60 dB. Un clic sur la ligne n'accorde pas. Quand l'un des
curseurs atteint sa butée, la ligne s'arrête. Le niveau réf. va de −20 à
+40 dB, vers le haut autant que dans Détail : depuis le réglage d'origine, S9 se tire ainsi jusqu'au bord
supérieur. La ligne n'existe qu'avec
l'unité S, dBm ou dBµV et une référence pour S9 (voir *Unit* en 5.3). En dBm
et dBµV, c'est la ligne jaune à −93 dBm ou 14 dBµV. La plage se règle par pas
de 1 dB.

### 5.3 Section Bandscope

![La section Bandscope.](images/fr/rig_scope.png)

Chaque liste met son nom devant la valeur, par exemple *Resolution coarse*. Les listes forment trois groupes. **Bandscope** réunit ce qui vaut à la fois pour le spectre et la cascade (*Window* et *Colors*). **Cascade** contient *Speed* et *Levels*. **Spectre** compte trois colonnes : *Resolution* et *Smoothing*, à côté *Peak*, *Peak label* et *Unit*, et à droite *Max hold* avec sa case en dessous.

**Resolution** (résolution) va de *coarse* à *very fine*. Plus fine sépare mieux des
signaux proches, mais demande plus de calcul. **Speed** règle la vitesse de
défilement de la cascade (*fast*, *medium*, *slow*).

**Levels** détermine comment la cascade répartit ses couleurs. Avec *Auto*, elle les trouve seule : le bruit reste dans le bas sombre de l'échelle de couleurs et garde ses nuances fines, les signaux deviennent clairs. Avec *Ref/Range*, elle prend le niveau de référence et la plage comme le spectre, à la manière de SDR#. Ces deux réglages commandent alors aussi la cascade. *Levels* vaut de même pour les cascades de *Detail*, autour du VFO et de l'audio. Avec *Ref/Range*, elles suivent là les propres réglages de niveau de référence et de plage de la vue Detail.

**Window** choisit la fonction de fenêtrage pour le calcul du spectre :
Hann, Blackman-Harris, Youssef-Touil ou Kaiser-Bessel. Imaginez-les comme
différents verres de lunettes. L'un montre les signaux plus nettement,
l'autre fait moins baver les signaux forts sur leurs voisins. Hann convient
presque toujours.

**Colors** choisit le jeu de couleurs de tous les affichages à la fois :
Bandscope, Détail, BF, balise MM et S-Plot. *StyXmtr Def#1*, *StyXmtr Def#2* et *StyXmtr Def#3* vont du bleu nuit au
turquoise et au jaune, presque jusqu'au blanc, avec une courbe jaune. Elles ne
diffèrent que par la surface sous la courbe du spectre : Def#1 ne dessine que la
ligne, Def#2 la remplit uniformément, Def#3 en dégradé. D'usine, c'est Def#1. *Spectravue* vient du logiciel SDR du même nom et va du noir au bleu, au turquoise et au vert, puis au jaune, au rouge et au rose ; ses courbes sont orange aussi. Le changement recolore aussi ce qui
est déjà dans la cascade.

StyXmtr fournit en outre dix palettes sous forme de fichiers : les palettes de
cascade qu'Alexandru Csete a réunies pour SatNOGS (Black-white, Blue-white,
Current, Glow, Linrad, Nature, RGB1, RGB2 et SDR#) et *WebSDR*, aux couleurs des pages WebSDR, du noir au bleu, au violet et à l'orange, puis au jaune et au blanc. Au premier démarrage, StyXmtr les place dans le
dossier des palettes personnelles. Vous les y modifiez, renommez ou supprimez
comme les vôtres. Ce que vous supprimez ne revient pas. Si l'une de vos palettes
porte déjà le même nom, la vôtre reste intacte.

Chaque palette fixe aussi comment StyXmtr dessine la surface sous la courbe du
spectre. Pour une palette personnelle, vous le choisissez dans *Paramètres >
Palettes de couleurs* à **Surface** et l'enregistrez avec *Enregistrer*, comme
les couleurs. *Dégradé* dessine dans la couleur de la courbe, soutenu au niveau
du bruit, pâle vers le bord inférieur. StyXmtr Def#3 et Spectravue dessinent ainsi aussi. *Uniforme* remplit la surface partout avec la même intensité. *Ligne
seule* omet la surface et ne dessine que la courbe. Cela vaut pour le bandscope
et la vue détaillée. Pour une palette intégrée avec une autre surface, créez une
copie avec *Nouveau*. Dans le fichier de la palette, le choix figure sous
`"fill"` avec `gradient`, `solid` ou `line`. Sans ce champ, par exemple dans une
palette venue de SDR++, le dégradé s'applique.

**Peak** marque les 3, 5 ou 7 signaux les plus forts. Dans **Peak label**,
vous choisissez ce qu'affichent les repères : un symbole, le niveau
ou la fréquence. **Unit** met l'échelle en S, dBm ou dBµV. Sur QO-100, cela ne
fonctionne qu'avec la balise accrochée, car elle fournit la référence pour
S9. Sur 2 m, 70 cm, 23 cm et 13 cm, S9 = −93 dBm s'applique, et l'unité y est
toujours sélectionnable.

**Max hold** (maintien des crêtes) fonctionne comme sur l'IC-7300 : pour chaque
fréquence, le spectre garde le niveau le plus haut sous forme d'une fine ligne
blanche au-dessus de la courbe. Vous voyez ainsi un signal qui n'apparaît
qu'un instant. Au choix : *Off*, *3 s*, *10 s*, *30 s* ou *Permanent*. Une
fois le temps de maintien écoulé, la ligne saute à cet endroit au niveau
actuel ; avec *Permanent*, elle reste. Choisissez de nouveau la valeur et la
ligne repart de zéro. C'est aussi le cas si vous changez la plage affichée,
*Niveau réf.* ou *Plage*.

Juste en dessous se trouve la case **Maintien lissé**. Sans la coche, Max hold
garde les crêtes des images non lissées. Un signal bref que le lissage
retirerait de la courbe reste ainsi visible, et la ligne passe souvent
nettement au-dessus de la courbe. Avec la coche, Max hold reprend le lissage
de *Smoothing* et la ligne reste proche de la courbe. À la
livraison, la case est décochée ; sans Max hold, elle est grisée.

**Smoothing** lisse la courbe du spectre en quatre niveaux : *Off*, *low*,
*medium* et *high*. Il mélange chaque image avec les précédentes : le plancher
de bruit se calme, et un nouveau signal apparaît tout de même immédiatement.
Il agit seulement sur la courbe, pas sur la cascade, mais sur chaque spectre,
y compris celui de la vue Détail. Dans le grand bandscope, chaque niveau agit
autant à chaque fréquence d’échantillonnage. Il livre toujours le même nombre
d’images par seconde ; à 1,344 MS/s, chaque image moyenne plus de FFT. C’est
aussi pourquoi la cascade défile à la même vitesse à chaque fréquence. La hauteur de la cascade se règle dans
*Paramètres > Apparence*.

### 5.4 Section Détail

La vue détaillée a deux moitiés, une sorte de loupe. À gauche, vous voyez les
environs du VFO, quelques kHz de part et d'autre. À droite, vous voyez le son
de réception lui-même, c'est-à-dire ce qui sort du haut-parleur. Chaque moitié
montre spectre et cascade, et celle de droite peut aussi montrer la forme
d'onde. En dessous, vous choisissez ce qui est affiché (*All*, *Spectrum*,
*Waterfall*, *Spectrogram*, *Waveform*), ainsi que le span, le niveau de
référence et la plage. Un clic dans la moitié gauche accorde le VFO sur cet endroit.
Vous pouvez aussi faire glisser la ligne rouge du VFO au milieu, comme dans la
grande cascade (5.1) et avec le même pas d'accord. L'image reste immobile, et la
ligne la traverse avec le filtre. Un bord peut rester vide pendant ce temps. Quand
vous relâchez, le VFO se retrouve au milieu.

Comme dans la grande cascade, une ligne rouge à gauche marque la fréquence de
réception. Deux lignes rouges en pointillé marquent le début et la fin du
filtre choisi (FIL 0 à FIL 3), et la zone entre elles est légèrement éclaircie.
La grande cascade ne montre que la ligne du VFO.

Quand la moitié droite est sur *Spectrum*, une ligne en pointillés de la teinte des lignes verticales du bandscope
marque 1 kHz. Vous estimez ainsi la hauteur du son d'un coup d'œil, par
exemple en vous calant sur une balise. Les autres vues n'affichent pas la
ligne.

Si vous réduisez le span, l'affichage devient plus fin. StyXmtr ne calcule
alors que la partie visible et l'échantillonne plus finement, jusqu'à quatre
fois plus fin que d'habitude (environ 3 Hz au lieu de 11,7 Hz par point). Vous
séparez ainsi deux tonalités distantes de quelques hertz seulement. En
contrepartie, l'image réagit un peu plus lentement ; au niveau le plus fin, une
ligne couvre environ 0,3 s. Une tonalité ressort aussi
davantage du bruit, car le bruit se répartit sur plus de points.

En WFM, la moitié gauche montre tout l'émetteur de radiodiffusion, jusqu'à
±100 kHz autour du VFO. La droite va jusqu'à 20 kHz, vous voyez donc aussi la
tonalité pilote à 19 kHz. StyXmtr garde des valeurs de span propres à la WFM,
les autres modes gardent les leurs.

La moitié droite propose en plus *Spectrogram*. Elle montre alors le son de
réception sous forme de spectrogramme : la fréquence à la verticale, 0 Hz en
bas et le span en haut. Le temps défile à l'horizontale ; la colonne la plus
récente est à gauche et se déplace vers la droite. Vous lisez la fréquence à
gauche et les secondes en bas. Un sifflement continu apparaît comme une ligne
horizontale.

*Waveform* défile aussi de gauche à droite : le plus récent est à gauche, et
l'axe du bas compte à rebours depuis 0 en millisecondes.

### 5.5 Section Réception

![La section Réception.](images/fr/rig_rx.png)

**HW AGC** est la commande automatique de gain (CAG) dans le Pluto. Vous choisissez
*HW AGC Off*, *HW AGC Slow* ou *HW AGC Fast*. **Filtre** et **NR** portent aussi leur nom dans la valeur. À l'arrêt, c'est le **Gain HF** fixe de 0 à
70 dB qui s'applique.

**DSP AGC** est la deuxième commande. Elle travaille dans l'ordinateur, derrière le filtre, et garde
le son au même volume. La liste se trouve sous le gain HF, avec le curseur **Gain DSP** en
dessous. Avec *DSP AGC Auto*, StyXmtr règle le gain lui-même et le curseur montre le gain utilisé.
Si vous choisissez *DSP AGC Off*, c'est le gain fixe réglé avec le curseur qui
s'applique, de -20 à 60 dB. StyXmtr commence avec la dernière valeur de la commande, le son ne fait
donc pas de saut. Avec Off, les signaux forts restent forts et les faibles restent faibles. Si le
niveau monte beaucoup, StyXmtr limite le son, qui devient distordu. Baissez alors le gain. En FM,
WFM, RADE et RADE V2, il n'y a rien à choisir et la liste est grisée. Les récepteurs Memory règlent
toujours leur niveau eux-mêmes. StyXmtr retient le réglage pour chaque radio.

**Filtre** choisit l'une des quatre largeurs de filtre par mode (FIL 0 à
FIL 3). Avec **Largeur filtre**, vous ajustez le filtre choisi : en BLU et CW
de 100 à 3500 Hz, en AM et FM de 2 à 20 kHz.

**NR** active la réduction de bruit. La méthode s'appelle OM-LSA. Elle apprend
à quoi ressemble le bruit constant et le retire, un peu comme votre oreille
finit par ne plus entendre le ronronnement d'un ventilateur. **NR niveau**
fixe la force de son action. En RADE et dans les modes de données, elle reste
désactivée, car elle y fausserait le signal.

**ANT RX** se trouve dans la barre latérale au-dessus de Band et n'apparaît
que si votre Pluto offre deux entrées de réception. Pour
cela, son firmware doit être en mode `2r2t` (`fw_setenv mode 2r2t`, puis
redémarrer) ; un Pluto Plus est souvent livré ainsi. Vous choisissez
*ANT RX1* ou *ANT RX2*. StyXmtr retient le choix pour chaque bande. Avec le
LNB sur RX1 et l'antenne 2 m sur RX2, la réception bascule toute seule au
changement de bande. Une seule entrée passe par le réseau à la fois, la
quantité de données reste donc la même. Chaque bascule coupe la réception
pendant environ 20 ms. L'émetteur se choisit à part, avec ANT TX juste à côté (paragraphe 7.2). ANT RX n'apparaît qu'avec le mode 2R2T activé (*Paramètres > Radio*, chapitre 10).

**Auto notch** (dans la barre latérale) cherche les sifflements, par exemple une porteuse au milieu
d'une conversation, et les supprime de lui-même.

**Excursion FM** s'applique à la réception et à l'émission en N-FM. Choisissez
*±2,5 kHz* pour la canalisation de 12,5 kHz prévue par le plan de bande du
DARC, ou *±5 kHz* pour les appareils en canalisation de 25 kHz. Si une
station sonne distordue ou très faible, l'excursion ne correspond souvent
pas.

### 5.6 Section S-Plot

La courbe montre la force du signal des 1, 5, 15 ou 60 dernières minutes, une
valeur par seconde. Vous voyez ainsi, par exemple, si une station faiblit
lentement. L'unité se choisit comme pour la cascade (S, dBm, dBµV), et il y a en
plus *S/N* et *Beacon S/N*. À droite figurent la valeur actuelle ainsi que le maximum, la
moyenne et le minimum de la période. Pour S, dBm et dBµV, la courbe a besoin de
la balise accrochée comme référence. La courbe et la surface ressemblent au
spectre du Bandscope, dans le schéma de couleurs choisi là sous *Colors*.

**S/N** montre l'historique du S/B que vous trouvez aussi parmi les instruments
(section 4.2) : de combien le signal au VFO dépasse le bruit, en dB. Il n'a pas
besoin d'une balise accrochée.

Sous l'unité se trouve **Lisser**. Cochez-le et la courbe se calme, car chaque
point montre alors la moyenne des dernières secondes. Leur nombre dépend de la
période : 5 s pour 1 min, 10 s pour 5 min, 30 s pour 15 min et 60 s pour 60 min.
Le bord droit reste le présent. Les valeurs à droite de la courbe ne sont pas
lissées, vous y voyez toujours les vrais pics et creux.

**Beacon S/N** vous aide à pointer la parabole. La force du signal n'y sert à
rien, car la balise est la référence du S9 : avec le VFO dessus, la courbe
indique toujours environ S9. Avec *Beacon S/N*, vous voyez à la place, en dB,
de combien la balise dépasse le bruit à côté d'elle. Le bruit du LNB et du
transpondeur y est compris, et aucun étalonnage n'est nécessaire. La balise n'a
pas non plus besoin d'être accrochée. Il suffit que StyXmtr l'ait trouvée ;
jusque-là, un tiret s'affiche. Le titre indique la balise mesurée. Par défaut,
c'est la balise centrale.

Tournez la parabole par petits pas et attendez environ une seconde après
chacun, c'est le rythme des nouvelles valeurs. Seul compte le fait que la
courbe monte ou descende. Le chiffre lui-même est plus élevé que le S/B des
instruments (section 4.2), car StyXmtr mesure une tranche très étroite autour de la
balise. Les valeurs de balises différentes ne se comparent pas. StyXmtr enregistre toutes les
unités à la fois. Si vous changez d'unité, l'historique s'affiche aussitôt.

### 5.7 Volume et squelch

**Volume** (*AF* dans le panneau latéral) va de 0 à 200 %. En USB-D, LSB-D, CW-D et CW-R-D, le réglage s'arrête à 100 %, car au-delà le limiteur mélangerait les signaux de données entre eux. RADE et RADE2 vont jusqu'à 200 %, puisque le limiteur n'y reçoit que la parole déjà décodée. Le **Squelch** garde le haut-parleur silencieux
tant que seul du bruit arrive. La liste se trouve à gauche et le **seuil** à sa
droite :

* **SQL-Off** : le squelch est désactivé, vous entendez tout.
* **SQL-Level** : il s'ouvre dès que le signal dépasse le seuil.
* **SQL-Level&Voice** : il ne s'ouvre que si le signal dépasse le seuil et que
  quelqu'un parle. Une porteuse ou le bruit restent muets.

Tant que le squelch est actif, la liste est surlignée en couleur. Le seuil va
de 0 à 100 % et fixe la netteté que le signal doit avoir. Il agit avec SQL-Level et
avec SQL-Level&Voice. Avec SQL-Level&Voice, 0 % signifie que seule la détection de la parole décide.

### 5.8 Section Transcription

Transcription écrit ce qui est dit et l'affiche dans une fenêtre à part. Si vous
le souhaitez, la traduction en allemand ou en anglais figure sous chaque ligne.
Vous pouvez ainsi suivre un QSO en italien ou en espagnol sans parler la langue.

**Remarque :** Transcription est expérimentale. Le texte peut être faux, surtout
avec des signaux faibles et pour les indicatifs. La traduction est faite par une
machine, et elle manque parfois le sens. Attendez-vous aussi à ce que le
comportement et les commandes changent dans les prochaines versions.

La fonction est prévue pour QO-100. Elle existe dans les deux layouts, mais pas
sur le Raspberry Pi. La puissance de calcul n'y suffit pas : même le petit
modèle suit à peine, et le Pi se bride à cause de la chaleur. Sur le Pi, la
section n'affiche donc qu'une remarque. En haut,
la section a la touche et trois choix :

* **Transcription** lance la reconnaissance et ouvre la fenêtre. Un second clic
  arrête les deux, tout comme la fermeture de la fenêtre.
* **Modèle** : *Turbo* reconnaît le mieux, dialectes compris. *Small* est plus
  petit et calcule plus vite, mais fait plus d'erreurs. Par défaut Turbo.
* **Langue** : laissez *Auto*. StyXmtr reconnaît alors à chaque passage la
  langue parlée. Si vous fixez une langue et qu'une autre arrive, le modèle la
  traduit en cachette, et mal.
* **Traduire** : *Off*, *German* ou *English*. Si le texte est déjà dans la
  langue cible, il n'y a pas de traduction.

En dessous viennent le bouton **Save text** et la case **Own TX** (voir plus bas). Save text allumé, StyXmtr écrit chaque ligne
aussitôt dans un fichier texte du dossier des enregistrements. Il porte le nom
d'un enregistrement mais se termine par `.txt`, par exemple
`20261213_092600UTC_10489850kHz.txt`. À côté, la section indique ce qui se
passe : *Chargement du modèle …*, puis par exemple
*en cours · 0,65 × temps réel · Langue : German*. Le nombre dit combien de
temps StyXmtr met pour une seconde de son. S'il dépasse 1 ou si la ligne
affiche *ne suit pas*, choisissez Small.

![La fenêtre Transcription. Sous chaque ligne figure la traduction, les indicatifs sont en gras.](images/fr/transcription.png)

**La fenêtre** montre une ligne par passage : heure en UTC, fréquence en kHz, la
langue reconnue et le texte. La ligne la plus récente est en bas. Les indicatifs
sont en gras, même épelés : « Delta Lima One Echo Golf Lima » devient DL1EGL.
Les locators aussi : « Juliet Oscar 31 India Echo » devient JO31IE.
La traduction est sur la ligne en dessous, un peu plus claire. Si vous changez
de fréquence de plus de 1 kHz, un trait avec la nouvelle fréquence sépare les
lignes. **Copy** met tout le texte dans le presse-papiers, **Clear** vide la
fenêtre.

D'origine, StyXmtr ne transcrit pas votre propre émission. Tant que le PTT est
enfoncé, la reconnaissance se repose. Sur QO-100, vous vous entendez pourtant
revenir du satellite. Cochez **Own TX** et StyXmtr transcrit aussi votre
passage, tel qu'il revient du satellite. Ces lignes portent *TX* devant la
langue, par exemple *TX FR*. Vous voyez ainsi si l'on vous comprend bien. Sur
les autres bandes rien ne revient pendant l'émission, la touche n'y change
rien.

**Télécharger les modèles.** Les modèles sont trop gros pour l'installateur. À
la première mise en marche, la section demande donc d'abord. Elle indique
combien de Mo manquent, d'où ils viennent et dans quel dossier ils vont. Avec
**Download**, StyXmtr les télécharge, une barre montre la progression et
**Cancel** interrompt. Ensuite la fenêtre s'ouvre. La première fois que vous
choisissez une traduction, la section demande de la même façon. Les tailles :

| Quoi | Taille | Source |
|---|---|---|
| Modèle Turbo | 575 Mo | huggingface.co |
| Modèle Small | 191 Mo | huggingface.co |
| Traduction en allemand | 717 Mo | github.com |
| Traduction en anglais | 753 Mo | github.com |

Les modèles se trouvent ensuite dans le dossier `StyXmtr/Modelle` de votre
dossier personnel. StyXmtr vérifie chaque fichier par une somme de contrôle
avant de s'en servir. Le téléchargement est la seule fois où Transcription va
sur internet. Votre ordinateur calcule lui-même la reconnaissance et la
traduction, et rien n'en sort.

StyXmtr traduit depuis l'allemand, l'anglais, le français, l'italien,
l'espagnol et le néerlandais. Vers l'allemand, le néerlandais passe par
l'anglais, ce qui coûte un peu de précision. Transcription reconnaît plus de
langues qu'elle n'en traduit. Une ligne dans une autre langue reste alors sans
traduction, et la ligne d'état en donne la raison.


### 5.9 Section CW Decoder

Le CW Decoder écrit la CW reçue sous forme de texte. Il travaille sur votre ordinateur
et n'a besoin ni d'Internet, ni d'un second programme, ni d'un câble virtuel. Il n'y a
rien à télécharger non plus : le modèle de reconnaissance est déjà dans StyXmtr.

**Remarque :** le CW Decoder est expérimental. Le texte peut être faux, surtout avec
des signaux faibles et une manipulation manuelle irrégulière. Vérifiez un indicatif à
l'oreille avant de le noter dans le log.

![La section CW Decoder. Les indicatifs sont en gras, le texte gris à la fin peut encore changer.](images/fr/cw_decoder.png)

Voici comment faire :

1. Réglez CW, CW-R, CW-D ou CW-R-D. Dans les autres modes, le décodeur ne lit pas, et
   la section le signale.
2. Ouvrez la section avec le bouton **CW Decoder**, puis cliquez à l'intérieur sur la
   touche **CW Decoder**. Un second clic l'éteint. Il est éteint après chaque démarrage
   de StyXmtr.
3. Accordez la station comme vous écoutez la CW d'habitude. Inutile de tomber
   exactement sur la tonalité. Le décodeur la cherche tout seul et la suit si elle
   dérive lentement.

À côté de la touche, vous voyez ce qui se passe :

| Affichage | Signification |
|---|---|
| *cherche une tonalité* | Il tourne, mais n'entend pas de manipulation. |
| *tonalité à 612 Hz* | C'est la station qu'il est en train de lire. |
| *en pause, émission propre* | Vous émettez, il se repose pendant ce temps. |
| *3 s perdues, l'ordinateur ne suit pas* | L'ordinateur est surchargé, il manque un bout de texte. |

**Le texte** s'affiche directement dans la section, précédé de l'heure en UTC et de la
fréquence en kHz. La ligne la plus récente est en bas. Ce qui ressemble à un
indicatif est en gras. La fin de la ligne en cours est grise, car elle peut encore
changer. Au bout de deux à trois secondes, elle est définitive. Une nouvelle ligne
commence après une pause, avec une autre station, après votre propre émission et quand
vous changez la fréquence de plus de 50 Hz. StyXmtr coupe les passages très longs après
300 caractères. Si vous remontez dans la liste, elle reste là. Elle suit de nouveau dès
que vous êtes tout en bas. **Copy** met tout sous
forme de texte dans le presse-papiers, **Clear** vide la liste. StyXmtr garde les
500 dernières lignes, mais seulement jusqu'à ce que vous le quittiez.

Si vous fermez la section, le décodeur continue de lire en arrière-plan. Vous retrouvez
le texte en la rouvrant. Pour l'éteindre, cliquez sur la touche **CW Decoder** dans la
section.

**Plusieurs stations dans le filtre.** Le décodeur n'en lit qu'une à la fois. Il prend
la tonalité manipulée la plus forte et préfère celles qui sont proches de votre tonalité
CW, 600 Hz par défaut. Il ignore une porteuse continue. S'il lit la mauvaise station,
accordez celle que vous voulez sur votre tonalité CW ou choisissez un filtre plus
étroit.

**Ce qu'il sait faire et ce qu'il ne sait pas.** Il connaît les lettres de A à Z, les
chiffres, le point, la virgule, la barre oblique et le point d'interrogation. Il ne
connaît ni les trémas ni les signes de service comme SK. Dans nos essais avec des
signaux générés de 16 à 30 WPM, il lisait presque sans erreur jusqu'à environ 8 dB sous
le bruit, mesuré dans 2,5 kHz de bande passante. À 12 dB sous le bruit, un caractère sur
quatre était déjà faux. Avec une manipulation manuelle et sur une bande chargée,
attendez-vous à plus d'erreurs. Souvent les caractères sont alors justes, mais pas les
espaces entre les mots.

Le décodeur n'écrit pas votre propre émission. Il reprend une seconde après que vous
avez relâché le PTT, pour que sur QO-100 votre écho du satellite ne se retrouve pas non
plus dans le texte. Il lit toujours la réception principale, même pendant que vous
écoutez un récepteur mémoire.


## 6. VFO, bandes et mémoires

### 6.1 L'affichage de fréquence

Le grand affichage montre la fréquence de réception. Devant figure le VFO actif, **VFO A** ou **VFO B**. Avec Split activé, **RX** suit : le VFO affiché reçoit, l'autre émet. Dès que vous émettez en Split, l'affichage passe au VFO qui émet et montre sa fréquence avec **TX**. Pendant ce temps, il ne se règle pas. Avec la molette au-dessus
d'un chiffre, vous accordez exactement cette position. Un clic sur un chiffre
fait de sa position le pas d'accord pour la molette sur la cascade, et il est
alors souligné. L'affichage compte en kHz et écrit l'unité après les chiffres. Les trois chiffres après la virgule sont les hertz, et une espace sépare les groupes de trois devant : `10 489 750,000 kHz`. En dessous figure en MHz la fréquence sur laquelle vous émettez, et
sur QO-100 aussi la liaison montante. Si un convertisseur TX est saisi, la fréquence sur laquelle le Pluto lui-même émet figure derrière. Sur cette ligne, les décimales sont elles aussi groupées par trois : `10 489,750 000 MHz`. Le pied de fenêtre montre lui aussi la fréquence en MHz, avec six décimales.

Un clic dans la moitié supérieure d'un chiffre monte la fréquence de cette
position, un clic dans la moitié inférieure la descend. La position devient
aussi le pas d'accord.

Si vous maintenez le bouton de la souris enfoncé sur l'affichage, un pavé
numérique s'ouvre au bout d'un peu moins d'une seconde. Le champ contient déjà
la fréquence du VFO, marquée en bleu. Si vous commencez à taper, le premier
chiffre remplace la fréquence marquée. Pour la modifier, cliquez à l'endroit
à changer ou allez-y avec les flèches. Les nouveaux chiffres s'insèrent au
curseur, **⌫** efface le chiffre avant lui, Suppr celui d'après. **MHz**,
**kHz** et **Hz** choisissent l'unité, même avant le premier chiffre. StyXmtr
convertit le nombre du champ, la fréquence reste donc la même. Seule
**Entrée**, en bas à droite, ou la touche Entrée de l'ordinateur l'applique.
Ainsi, 144,3 en **MHz** puis **Entrée** règle 144,300 MHz. L'unité choisie est
écrite sur la touche Entrée, et StyXmtr la retient pour la fois suivante, avec
l'unité à côté du champ de fréquence du groupe VFO. Ctrl+C met la
sélection dans le presse-papiers, ou toute la saisie si rien n'est
sélectionné. Ctrl+V insère au curseur une fréquence du presse-papiers ; sur
Mac, prenez Cmd+C et Cmd+V. Les espaces ne gênent pas, le point et la virgule
comptent comme séparateur décimal, et si une unité suit, StyXmtr la choisit
aussi. À la souris, faites un clic droit dans le champ : un menu s'ouvre avec
**Couper**, **Copier**, **Coller** et **Tout sélectionner**. **C** efface toute la saisie, et
Échap ou **Annuler** ferment le pavé. Vous pouvez déplacer le pavé à la souris
par sa barre de titre. À la prochaine ouverture, il revient au centre. Si la
fréquence est en dehors de ce que StyXmtr peut recevoir, le pavé reste ouvert
et le signale.

Les flèches accordent aussi. **Gauche** et **droite** déplacent le soulignement
d'une position, **haut** et **bas** changent la fréquence d'exactement ce pas.
Cela fonctionne tant qu'aucun champ, curseur ou liste n'a besoin des touches.
Après Entrée dans le champ de fréquence ou un clic sur un chiffre, elles
reviennent à l'affichage.

Si vous accordez par pas de 100 Hz ou plus fins, StyXmtr affiche en haut à gauche une vue fine, à la même hauteur et de la même
taille que les instruments à droite. Elle montre la FI autour du VFO, en haut
le spectre et en bas la cascade, moitié-moitié. La
ligne rouge est le VFO, les lignes pointillées sont les bords du filtre. La section commence au VFO et couvre le filtre réglé, FIL0 à FIL3, jusqu'à son bord extérieur. En USB, elle montre exactement la bande passante au-dessus du VFO, en LSB celle du dessous, et en haut à gauche on lit alors par exemple « 0 … +2,80 kHz ». Si le filtre se trouve des deux côtés du VFO, comme en CW, AM ou FM, elle va d'un bord du filtre à l'autre. Choisissez un autre filtre, et la section suit aussitôt. Le niveau de référence, la plage et le partage entre spectre et cascade se règlent dans *Paramètres > Apparence > Vue fine* ; en usine 0 dB, 60 dB et moitié-moitié. En WFM, il n'y a pas de vue fine. Un clic dans la vue fine accorde à cet endroit à 10 Hz près, et la
molette au-dessus continue d'accorder. Dix secondes après le dernier pas
d'accord, elle disparaît d'elle-même. Peu importe avec quoi vous accordez :
molette sur le bandscope, grand affichage de fréquence, flèches, commande MIDI
ou console Logitech.

Sous *Paramètres > Apparence*, la vue fine a son propre titre, **Vue fine**. Si vous n'en avez pas besoin, décochez-y **Afficher pendant l'accord**. Elle est cochée par défaut. En dessous, vous réglez **Niveau réf.** (−40 à +40 dB), **Plage** (20 à 120 dB) et **Partage spectre | cascade** (15 à 85 %). Dès que vous déplacez l'un des trois réglages, StyXmtr affiche la vue fine dans le bandscope, même sans la case cochée, et vous voyez tout de suite l'effet. Elle disparaît après 10 s sans autre changement. Le Pluto doit être connecté pour cela. La case et les trois réglages n'appartiennent à aucune disposition et se changent toujours, aussi dans un layout standard.

**Lignes de repère pour les modes numériques :** Vous voyez ici d'un coup d'œil
si un signal numérique est bien placé. La vue fine affiche pour cela deux lignes
en pointillés : c'est là que doivent se trouver les deux bords du signal. La
bande colorée autour de chaque ligne montre l'écart permis. Accordez de façon que
les deux bords soient dans leurs bandes, et le décodeur pourra capter le signal.
Il doit bien sûr aussi être assez fort.

StyXmtr n'affiche que les lignes utiles sur le moment :

* dans les modes **RADE** et **RADE V2**, celles de ce mode,
* en USB-D et LSB-D, celles de **HamDRM** ou de l'**ALT-Modem** tant que son
  panneau est ouvert. Si les deux sont ouverts, vous voyez les lignes des deux.

| Mode | Signal dans le son | Écart permis |
|---|---|---|
| RADE V1 | 720 à 2230 Hz | ±50 Hz |
| RADE V2 | 1040 à 1950 Hz | ±30 Hz, avec *AFC* ±85 Hz |
| HamDRM | 350 à 2830 Hz | ±140 Hz |
| ALT-Modem | 290 à 2810 Hz | ±320 Hz |

La vue fine ne montre que ce que le filtre laisse passer. Avec FIL 0, que StyXmtr
règle au passage en USB-D ou LSB-D, tout y tient. Avec un filtre plus étroit, la
ligne du haut peut manquer.

Pour HamDRM, fiez-vous au bord inférieur. Il est toujours presque au même
endroit, alors qu'un signal plus étroit s'arrête en haut jusqu'à 350 Hz plus tôt.

### 6.2 VFO A et B, RIT et XIT

**VFO A** et **VFO B** basculent entre deux fréquences. **A = B** copie A dans
B, **B = A** l'inverse, **A ⇄ B** échange les deux. Les VFO peuvent être sur
des bandes différentes. **Split** écoute sur un VFO et émet sur l'autre.

**RIT** décale seulement la réception, jusqu'à ±2500 Hz par pas de 10 Hz.
Vous récupérez ainsi une station sans quitter votre fréquence d'émission. Sur
QO-100, c'est le cas normal, car le LNB de l'autre station se déplace avec sa
température. **XIT** décale de la même façon seulement l'émission. Un clic
active ou désactive RIT ou XIT, un appui long remet le décalage à 0 Hz.

### 6.3 Auto-VFO et Auto-RIT

Les deux existent en USB et LSB sur QO-100.

**Auto-VFO** place une fois le VFO sur la porteuse de l'autre station.
Accordez-vous grossièrement sur un signal de voix et appuyez sur le bouton.
StyXmtr évalue aussitôt les cinq dernières secondes de réception et écoute si
besoin jusqu'à 15 secondes de plus. Dès que le résultat est clair, le VFO
saute, et l'émetteur suit. Sans résultat clair, le VFO reste en place.
L'affichage indique alors *ambigu* ou *pas de parole*.

**Auto-RIT** active le RIT et ajuste le décalage tant que l'autre station
parle. L'émetteur reste sur le VFO. Si vous mettez le VFO sur une autre
station, Auto-RIT recommence là-bas.

### 6.4 Section Memory

Les touches mémoire **M1**, **M2** et ainsi de suite retiennent fréquence, mode, filtre, NR et SQL. Une touche occupée affiche sa fréquence, et la cascade montre un repère
avec une ligne à cet endroit. Un clic sur une touche occupée y accorde et remet filtre, NR et SQL tels qu'ils étaient à la mémorisation.

Pour mémoriser, maintenez la touche enfoncée environ une seconde. Si elle était déjà
occupée, StyXmtr l'écrase. Un appui court sur **Clr** suivi d'une touche efface seulement cette
touche. Maintenez **Clr** enfoncé environ une seconde, et StyXmtr efface
toutes les mémoires. Avec
**+** et **−**, vous réglez le nombre de touches, de 8 à 50.

#### Récepteurs Memory

Un récepteur Memory vous permet de garder une fréquence à l'œil et à l'oreille pendant que le VFO est ailleurs. Les huit récepteurs MR1 à MR8 se trouvent dans la colonne au bord gauche de la fenêtre principale, sous le titre « Récepteurs Memory ». Ils ont leur propre mémoire et n'ont rien à voir avec les touches mémoire M1, M2 et ainsi de suite. Sous **Paramètres > Apparence**, vous pouvez aussi les mettre dans la colonne droite (section 10, ordre des colonnes).

![Deux récepteurs Memory : MR1 sur la balise CW basse, MR2 sur la balise centrale. On entend MR2 en ce moment, c'est pourquoi son bouton haut-parleur est vert.](images/fr/memory_rx.png)

Pour remplir un récepteur, accordez le VFO et gardez enfoncé environ une seconde le bouton **MR1** (jusqu'à **MR8**) du récepteur voulu. StyXmtr y mémorise la fréquence, le mode, le filtre, le NR et le SQL, puis l'allume. Le SQL mémorisé vaut alors aussi pour le son de ce récepteur. Ce qui y était déjà mémorisé est remplacé. De haut en bas, chaque récepteur montre :

- tant qu'il est allumé, un petit Bandscope : spectre et cascade à ±3 kHz autour de sa fréquence, comme la moitié gauche de la section Détail, avec le filtre. StyXmtr calcule pour cela un récepteur à part, et la réception principale ne s'en aperçoit pas. Le niveau de référence, la plage et le partage se règlent pour tous les récepteurs ensemble dans *Paramètres > Apparence > Récepteurs Memory* ; les curseurs du grand Bandscope ne les touchent pas. Les couleurs, le lissage et Levels viennent du grand Bandscope. Le Bandscope fait toujours 85 pixels de haut. Si tous les récepteurs ne tiennent pas dans la fenêtre, la colonne défile avec la fenêtre.
- une rangée de trois boutons. Tout à gauche, le large bouton **MR1**. Quand une fréquence est mémorisée, le bouton l'affiche. Un clic éteint le récepteur et le rallume, ses données restent. Un appui long mémorise à nouveau le VFO. Laissez la souris sur le bouton pour voir le mode, le filtre, le NR et le SQL. Le bouton haut-parleur garde son son, voir « Écouter ». À droite, **MR > VFO** accorde le VFO sur le récepteur, et vous entendez de nouveau la réception principale.

Si vous avez besoin de moins de récepteurs, choisissez un nombre plus petit sous **Paramètres > Apparence**, dans **Nombre de récepteurs Memory**. La colonne n'affiche alors que MR1 jusqu'à ce nombre. Les récepteurs masqués se reposent mais gardent leur fréquence et leurs réglages ; ils reviennent dès que vous augmentez le nombre.

Chaque récepteur allumé coûte un peu de puissance de calcul, sur un PC Windows courant environ 3 % d'un cœur de CPU. Un récepteur éteint ne coûte rien, même s'il garde encore une fréquence. Tant que vous n'écoutez pas un récepteur, StyXmtr ne calcule pour lui que la valeur S, le S/N et le Bandscope. Il ne calcule le son avec démodulateur et NR que lorsque vous écoutez ou que le récepteur joue sur un câble audio ou par TCI. Si votre ordinateur est à la peine, éteignez les récepteurs dont vous n'avez pas besoin pour l'instant.

La colonne défile avec le reste de la fenêtre principale grâce à sa barre de défilement ; elle n'en a pas en propre. Un clic sur le titre « Récepteurs Memory » replie les récepteurs. Si vous avez besoin de place, repliez toute la colonne avec le bouton **<** à gauche au-dessus du Bandscope. Si les récepteurs sont à droite, c'est le bouton de droite au-dessus du Bandscope. Dans les deux cas, les récepteurs continuent de tourner et vous entendez de nouveau la réception principale. **>** déplie la colonne, tout comme la mémorisation d'un récepteur par MIDI ou la console. Tant que la colonne est dépliée, la fenêtre principale est plus large de 297 pixels, ainsi tout le reste garde sa place habituelle.

**Écouter :** Tant que le pointeur reste sur un récepteur allumé, vous l'entendez à la place de la réception principale, et son bouton haut-parleur passe au vert. Éloignez la souris et la réception principale revient. Le bouton haut-parleur garde le son, même si la souris continue sa route. Un deuxième clic le libère, et le bouton haut-parleur d'un autre récepteur prend le relais. Sur un écran tactile, touchez simplement le bouton haut-parleur. Le volume et AF Mute agissent comme pour la réception principale.

Dans les modes de données (USB-D, LSB-D, CW-D, CW-R-D), vous entendez toujours la réception principale. Ainsi WSJT-X ne reçoit jamais le mauvais son. Recording et Transcription prennent eux aussi toujours la réception principale.

**Limites :** Un récepteur n'entend que ce que le Pluto reçoit de toute façon. À 1,344 MS/s, cela fait environ ±537 kHz autour du milieu de la plage de réception, à 0,768 MS/s environ ±307 kHz. Tout le transpondeur bande étroite y tient dans les deux cas. Si la fréquence est en dehors, sur une autre bande par exemple, le Bandscope affiche « Offset VFO trop grand ». Quand le VFO revient, il reprend tout seul. Sur une bande directe, le récepteur se met en pause pendant l'émission, comme la réception principale. WFM n'existe pas dans le récepteur Memory, et en RADE vous voyez le signal sans rien entendre.

**Si « Offset VFO trop grand » apparaît :** La radio ne reçoit qu'un morceau de la bande à la fois, comme une fenêtre par laquelle vous regardez la rue. Cette fenêtre se déplace avec le VFO. Un récepteur Memory, lui, reste sur sa fréquence. Si vous éloignez trop le VFO, cette fréquence n'est plus dans la fenêtre et le message apparaît. Rien n'est en panne, et la fréquence enregistrée est conservée.

La portée dépend de la fréquence d'échantillonnage :

| Fréquence d'échantillonnage | Largeur de la fenêtre | Écart entre VFO et MR |
|---|---|---|
| 0,768 MS/s | 610 kHz | jusqu'à 460 kHz |
| 1,344 MS/s | 1080 kHz | jusqu'à 810 kHz |
| 2,304 MS/s | 1840 kHz | jusqu'à 1380 kHz |
| 3,072 MS/s | 2460 kHz | jusqu'à 1840 kHz |

Jusqu'à cet écart, le récepteur Memory reçoit à coup sûr, qu'il soit au-dessus ou en dessous du VFO. StyXmtr place la fenêtre de façon que le VFO et le récepteur Memory y tiennent tous les deux. Si plusieurs récepteurs Memory sont allumés, ils doivent tenir avec le VFO dans une seule fenêtre, sinon l'un d'eux en sort. Pendant l'émission et pendant un enregistrement I/Q, StyXmtr ne déplace pas la fenêtre exprès pour un récepteur Memory.

Rapprochez le VFO de la fréquence du récepteur Memory et il reprend tout seul. S'il vous faut durablement plus d'écart, choisissez une **Fréquence d'échantillonnage** plus élevée (chapitre 10). Un RTL-SDR atteint au plus 2,304 MS/s.

**Un câble audio à lui :** Chaque récepteur Memory peut aussi transmettre son audio à un autre programme, par exemple à un second décodeur. Sous **Paramètres > Apparence > Récepteurs Memory**, choisissez dans **Câble audio virtuel** un câble virtuel (par exemple VB-Cable) pour MR1, MR2, etc., et réglez le même câble comme entrée dans l'autre programme. Le récepteur y joue tant qu'il est allumé. Le bouton haut-parleur, le volume et AF Mute n'y changent rien : le câble reçoit toujours le son complet. Il continue aussi dans les modes de données. Donnez à chaque récepteur son propre câble, sinon les sons se mélangent. Si le câble choisi manque, le récepteur y reste muet et ne passe pas sur le haut-parleur.

**Un port TCI à lui :** Au lieu d'un câble, un récepteur Memory peut aussi utiliser TCI, par exemple pour un second WSJT-X à côté de la réception principale. Sous **Paramètres > Apparence > Récepteurs Memory**, cochez le récepteur dans **Serveur TCI**. Par défaut, MR1 a le port 50011, MR2 le port 50012, et ainsi de suite jusqu'à 50018. Dans WSJT-X, choisissez *TCI Client RX1* comme pour la réception principale, mais indiquez le port de ce récepteur, par exemple `127.0.0.1:50011`. Chaque WSJT-X supplémentaire a besoin de sa propre instance (option de démarrage `--rig-name`).

Le programme reçoit le son et le S-mètre de ce récepteur et peut le régler : fréquence, mode, largeur du filtre, NR et squelch. Ce qu'il règle se trouve ensuite dans le récepteur Memory et **remplace les valeurs enregistrées**. Le VFO reste où il est. Ce port ne permet pas d'émettre, même avec TX Tune, et les données I/Q n'existent que sur le serveur TCI sous *Interfaces*. Le récepteur doit contenir une fréquence et être allumé, sinon le port annonce un poste éteint. Le bouton haut-parleur, le volume et AF Mute ne changent rien au son. S'il est trop faible ou trop fort, réglez le **Niveau RX** sous *Interfaces*, il vaut pour tous les ports TCI.

StyXmtr retient les huit récepteurs et rallume au démarrage suivant ceux qui étaient allumés. Tout cela fonctionne aussi quand le Pluto est branché sur le Pi et que StyXmtr s'y connecte par le réseau. Le son de chaque récepteur écouté ou jouant sur un câble audio ou par TCI coûte alors environ 96 kB/s de plus.

### 6.5 Bandes

![Il n'y a pas de balise sur 2 m. L'échelle utilise S9 = −93 dBm selon l'IARU Région 1.](images/fr/main_2m.png)

La liste **Bande** saute sur **QO-100** ou sur 2 m, 70 cm, 23 cm et 13 cm. Sur
QO-100, StyXmtr revient à la dernière fréquence utilisée là-bas.

Sur les bandes directes, la fréquence affichée est la fréquence à l'antenne,
sans LNB ni transpondeur. La correction par balise y est en pause. Le Pluto a
une tache parasite au milieu de sa fenêtre de réception, la composante
continue, un peu comme un grain de poussière au centre d'un objectif d'appareil
photo. StyXmtr place donc la fenêtre de sorte que cette tache ne tombe pas sur
votre fréquence, et la déplace dès que vous sortez par le bord.

Hors des bandes amateur, StyXmtr ne fait que recevoir. Il affiche alors
*réception seule*.

Vous saisissez les convertisseurs et le LNB dans *Paramètres > Radio*
(chapitre 10).


## 7. Émettre

Le bouton PTT de la barre latérale passe en émission et revient. La touche
**^** à gauche du 1 (sur un clavier allemand) fait la même chose : un appui
passe en émission, le suivant revient en réception. Elle ne tape aucun
caractère. Cela fonctionne sous Windows et sur Mac.

L'USB, la LSB et RADE s'émettent partout où l'émission est autorisée. StyXmtr
émet la **CW** seulement sur les bandes directes, sous forme de porteuse
manipulée. Le PTT reste maintenu 0,8 seconde après le relâchement, pour
qu'aucun relais ne claque entre deux caractères. Sur QO-100, il n'y a en CW
que l'aide au réglage. **AM** et **N-FM** ne fonctionnent aussi que sur les
bandes directes, car le transpondeur bande étroite n'autorise pas plus de
2,7 kHz de bande passante. La **WFM** est en réception seule.

Chaque émission s'arrête au plus tard avec la minuterie PTT, après 5 minutes
d'affilée en usine. Cela vaut pour le bouton, la touche **^**, le VOX, la
pédale, le MIDI et la console (section 10). La barre **PTT** sous les
instruments montre le temps qui reste (section 4.2).

La CW sur QO-100 reste possible avec un programme CW, dans les modes
**CW-D** et **CW-R-D** (paragraphe 9.6). StyXmtr émet alors le son du
programme comme en USB-D.

**Simplex sur les bandes directes :** sur 2 m, 70 cm, 23 cm et 13 cm, le
récepteur n'entendrait que votre propre signal pendant l'émission. StyXmtr le
coupe donc complètement pendant que vous émettez et arrête la cascade. Après le relâchement, la réception reste muette encore une demi-seconde environ, le temps que le Pluto ait tout émis. Ensuite le son et la cascade reprennent.

Sur QO-100, on reste en duplex, sauf si la radio est réglée sur *Simplex* (section 3.1) : vous vous entendez vous-même via le
satellite. Le niveau de ce retour se règle avec *Coupure RX en TX*.

### 7.1 Section Tune

Trois titres structurent la section : *Puissance d'accord* au-dessus de la
puissance TX-Tune, *Signaux de test* au-dessus des boutons de signal et
*Étalonnage de l'offset TX QO-100* au-dessus de **QTOC**. QTOC signifie
QO-100 TX Offset Calibration. Ce groupe n'apparaît que si la bande 13 cm/3 cm
est choisie.

À gauche, **Puissance TX-Tune** règle la puissance, et à côté vous voyez
aussitôt combien de dBm cela donne. À droite, les signaux sont rangés en trois
colonnes. La première contient **Sine** (sinus, 1000 Hz). La deuxième colonne a
**Two-tone** (deux tons, 700 et 1900 Hz) et **Pulsed tone** (tonalité pulsée,
1000 Hz, 100 ms allumée, 400 ms éteinte), la troisième **Noise** (bruit, 0 à
3000 Hz) et **Speech noise** (bruit vocal). Une quatrième colonne porte
**QTOC** et **Apply offset** pour l'étalonnage TX décrit plus bas.

Le bruit est blanc : jusqu'à 3000 Hz, toutes les fréquences ont la même force.
Le bruit vocal a le spectre moyen d'une voix. Sous 100 Hz et au-dessus de
500 Hz, il baisse de 6 dB par octave : à 2500 Hz, il est donc environ 12 dB
sous 400 Hz. Les deux ont la même valeur efficace, avec des crêtes environ
12 dB plus haut. Ils chargent l'amplificateur à peu près comme une voix
compressée, en moyenne environ 9 dB de moins que le sinus à puissance TX-Tune
égale. Pour mesurer la linéarité, le signal deux tons reste le bon choix.

Comme pour QTOC, un signal de test ne part que sur une fréquence libre. Après
l'appui, StyXmtr écoute 2 secondes le canal que le signal occuperait : la
largeur du mode à la fréquence d'émission, avec 250 Hz de marge de chaque côté.
Si un morceau de 500 Hz y dépasse le bruit de 2 dB ou plus, StyXmtr n'émet pas
et indique la raison sous les touches. Sinon le signal part. Si StyXmtr émet
déjà, par exemple PTT enfoncé, il n'écoute pas. Un second appui sur la même
touche repasse en réception, aussi pendant l'écoute. Si vous appuyez sur une autre touche pendant l'émission, seul le
signal change, il n'en part donc jamais qu'un. La touche appuyée s'allume, et
le temps restant défile sous les touches : après 90 secondes, StyXmtr repasse de
lui-même en réception.

Si vous enclenchez le PTT pendant le Tune, le Tune s'arrête aussitôt. Peu
importe que ce soit par le bouton, la touche **^**, la pédale, le VOX, le MIDI,
la console ou le manipulateur CW. Seul votre signal part alors, jamais les deux
à la fois. Cela vaut aussi tant que StyXmtr écoute encore le canal avant le
signal de test.

**PWR** et **Puissance TX-Tune** utilisent la même échelle : 100 %
correspond à la puissance maximale, 0 % à −37 dBm, juste au-dessus du seuil à
partir duquel le Pluto émet. Entre les deux, les pourcentages se répartissent
régulièrement en dB. Si la puissance maximale est réglée sur −12 dBm, par
exemple, 100 % donne exactement −12 dBm et 50 % donne −24,5 dBm.

#### Étalonner l'offset TX

Un Pluto sans horloge GPS émet un peu à côté de la fréquence réglée. La balise
corrige la réception, mais pas l'émetteur. De combien il s'écarte, StyXmtr le
mesure lui-même : **QTOC** émet pendant un peu plus de 4 secondes un
signal de mesure via QO-100 et cherche son propre écho dans la liaison
descendante.

Le signal de mesure part avec la puissance de **Tune-PWR**. Baissez d'abord
nettement la Tune-PWR, sinon le signal est déformé. La ligne à côté de
**QTOC** le rappelle aussi. Tant que QTOC émet, *On Air* s'allume dans la barre
d'état et la touche PTT est rouge.

Le signal de mesure est un signal PSK étalé, large de 1500 Hz, centré 1500 Hz
au-dessus de la fréquence d'émission (en dessous en LSB). Imaginez un bruit
discret avec une empreinte digitale : dans la cascade il se remarque à peine, et
StyXmtr le reconnaît pourtant sûrement. Le signal porte votre indicatif et un
numéro de passage. Ainsi StyXmtr ne confond l'écho ni avec d'autres stations ni
avec un passage précédent, et l'évaluation sait que l'écho est bien le vôtre.
Vous saisissez votre indicatif dans Paramètres, **Radio**. Si le champ
reste vide, StyXmtr prend l'indicatif enregistré. S'il n'y en a pas, StyXmtr le
demande directement dans la ligne au premier appui sur **QTOC** : tapez
l'indicatif, appuyez sur **Start**, et le passage commence. L'indicatif reste
enregistré.

Avant d'émettre, StyXmtr vérifie plusieurs choses. La balise doit être accrochée
et le mode doit être USB ou LSB. Si la balise n'est pas encore accrochée,
**QTOC** n'accepte pas l'appui et le signale dans la ligne d'à côté. La
fréquence d'émission et la plage de recherche (±5 kHz) doivent se trouver dans
la partie SSB du plan de bande. La plage des modes numériques jusqu'à 2700 Hz de
largeur de bande compte aussi, en montée de 2400,080 à 2400,150 MHz (en descente
de 10489,580 à 10489,650 MHz). Le signal de mesure fait 1500 Hz de large et y
tient. La correction par la balise doit aussi être activée
(*Paramètres > Radio*), sinon StyXmtr mesurerait aussi la dérive du LNB.
Si elle est coupée, **QTOC** n'accepte pas non plus l'appui et l'indique dans la
ligne voisine. Si elle est coupée pendant une passe, StyXmtr arrête d'émettre.
Le canal doit être libre ; StyXmtr l'écoute pendant 2 secondes. StyXmtr ne
surveille pas la force de votre écho ; la puissance dépend de vous. L'émission
se fait à la puissance TX-Tune. Commencez plutôt bas : l'écho peut rester sous
le bruit. Au démarrage, StyXmtr coupe RIT, Auto-RIT et NR pour qu'ils ne
faussent pas la mesure. La compensation d'offset reste telle quelle : on mesure
ce qui manque encore en plus. USB devient USB-D et LSB devient LSB-D, pour que
le signal de mesure sorte sans compresseur. Une fois le passage terminé, StyXmtr remet
le mode, RIT, Auto-RIT et NR comme avant.

À quelle distance de la balise centrale (10489,750 MHz) peut-on utiliser QTOC ?
Autour d'elle, 10489,655 à 10489,740 MHz et 10489,765 à 10489,845 MHz sont
libres. Toute la fenêtre où l'écho peut tomber doit se trouver dans l'une de ces
plages. Elle s'étend de 6 kHz de chaque côté du centre du signal : 5 kHz de plage
de recherche et 1 kHz pour la moitié de la largeur du signal avec un peu de
marge. En USB, le centre du signal se trouve 1,5 kHz au-dessus du VFO. Sous la
balise, le VFO peut donc être au plus sur 10489,7325 MHz, 17,5 kHz en dessous.
Au-dessus, QTOC fonctionne à partir de 10489,7695 MHz, 19,5 kHz au-dessus. En
LSB, le centre du signal se trouve 1,5 kHz sous le VFO ; les limites sont alors
au plus 10489,7355 MHz et au moins 10489,7725 MHz. Si le VFO est plus près de la
balise, QTOC n'émet pas, et la ligne à côté indique de où à où le signal
s'étendrait.

XIT reste allumé pendant la mesure. Il vous permet d'amener une grosse erreur
d'émission dans la plage de recherche : StyXmtr cherche l'écho autour de la
fréquence du VFO, mais le signal de mesure part décalé de la valeur XIT. Si
votre écho arrive par exemple 7 kHz trop haut, réglez XIT sur −2500 Hz. Il
tombe alors à 4,5 kHz de la fréquence du VFO, dans la plage de recherche. La
proposition tient déjà compte du décalage XIT.

Pendant le passage, la ligne d'à côté indique ce qui se passe. Un second appui
sur **QTOC** interrompt, et l'émetteur est libéré aussitôt. PTT, Tune
et changement de fréquence sont bloqués tant que l'étalonnage tourne.

À la fin, la ligne affiche l'écart mesuré, le rapport signal/bruit C/N0 et
l'offset TX proposé. StyXmtr n'applique rien de lui-même. Seul **Apply offset**
inscrit la proposition comme offset TX (Paramètres, Radio), et elle
s'applique aussitôt. Juste après, StyXmtr lance de lui-même un passage de
contrôle avec le nouvel offset. Si l'écart reste à 5 Hz ou moins, la ligne passe
au vert et l'émetteur est étalonné. Comme RIT et XIT étaient réglés contre
l'ancienne erreur d'émission, StyXmtr remet les deux décalages à 0. C'est
seulement maintenant, avant la passe de contrôle, qu'il coupe XIT, car son
décalage fait désormais partie du nouvel offset TX. RIT et XIT restent coupés
après la passe de contrôle.

Si StyXmtr ne trouve pas d'écho, la ligne donne la raison et il n'y a pas de
proposition. Le plus souvent, la puissance TX-Tune est trop faible, le canal est
occupé ou l'écart dépasse 5 kHz. Un écho faible n'a pas besoin d'arriver sans
erreur : StyXmtr compare les 80 bits à ce qu'il a envoyé, et 64 concordances
suffisent. Un signal étranger n'en atteint que 40 en moyenne. Le Pluto doit tout
de même fournir assez de puissance. Dans une station avec Pluto et parabole,
StyXmtr a lu l'écho sans faute entre −12 dBm et 0 dBm en sortie. Si un passage
se termine sans résultat, StyXmtr garde l'enregistrement de réception dans le
dossier StyXmtr/QTOC ; les dix derniers restent. Ils aident à comprendre un
défaut.

Parfois QTOC signale par exemple : « La fréquence d'émission a dérivé pendant
la mesure (5,8 Hz, 5,0 Hz admis). Mesure rejetée, veuillez relancer QTOC. »
Cette mesure porte sur le préambule. Le préambule est le début du signal de mesure,
une porteuse pure d'un peu plus d'une seconde. StyXmtr mesure sa fréquence dans
chacun de ses quatre quarts. Si les quarts s'écartent de plus de 5 Hz,
l'émetteur a dérivé pendant la mesure. StyXmtr ne se fie alors pas au résultat
et ne propose pas d'offset. La cause habituelle : un Pluto sans horloge externe
chauffe en émission et dérive de quelques hertz. Dans une station qui mesurait
correctement par ailleurs, c'était une fois 2,9 Hz. Appuyez simplement encore
une fois sur **QTOC** ; un Pluto déjà chaud dérive moins. Avec une référence
stable, un GPSDO ou une horloge externe, la dérive n'apparaît pas du tout.

Sous **Apply offset** se trouve **QTOC-Decode**. Case cochée, StyXmtr lit aussi
les signaux de mesure QTOC d'autres stations sur la fréquence réglée. Il cherche
là où se trouverait un signal émis depuis cette fréquence, 1500 Hz au-dessus (en
dessous en LSB), sur ±3 kHz. Quand StyXmtr reconnaît une trame, l'indicatif
s'affiche en vert au-dessus du bandscope, juste au-dessus de la fréquence
d'émission (VFO) de la station, soit 1500 Hz sous le centre du signal (au-dessus
en LSB), comme la marque FreeDV et les marques de mémoire. Au bout de 5 secondes
il disparaît. Un clic dessus règle la fréquence depuis laquelle la station a
émis. Votre propre écho y apparaît aussi quand vous appuyez vous-même sur
**QTOC**.

Pour une autre station, StyXmtr ne sait pas à l'avance ce que contient la trame.
Seule compte donc ici une trame dont la somme de contrôle est juste, et le
signal doit être un peu plus fort que votre propre écho. StyXmtr examine les
8 dernières secondes toutes les 3 secondes, l'indicatif apparaît donc quelques
secondes après la fin de la trame. La case est mémorisée et n'agit que sur
QO-100. Le chapitre 16 décrit exactement comment le signal est construit, pour
que d'autres programmes puissent aussi émettre et lire QTOC.

### 7.2 Section Émission

![La section Émission avec ses trois colonnes.](images/fr/rig_tx.png)

La section a trois colonnes. La puissance d'émission se règle avec **PWR** dans
la barre latérale, sous le titre Transmit (paragraphe 4.1).

La première colonne réunit les réglages qui aident votre voix à percer. Le **Compresseur** relève les
syllabes faibles et contient les fortes. **Compression** en règle la force,
de 1 à 10. Dans la deuxième colonne, **Écrêtage** coupe en plus les crêtes les plus hautes, de 0 à
10 dB. Avec **Écrêtage sur l'enveloppe**, StyXmtr n'écrête pas les
échantillons un par un, mais le contour du signal, puis filtre de nouveau sur
votre bande latérale. Votre signal devient ainsi plus fort sans que la
distorsion déborde à côté de votre bande latérale.

La troisième colonne façonne le son. **TBW** choisit la bande passante
d'émission : *WIDE* de 100 à 2900 Hz, *MID* de 300 à 2700 Hz, *NAR* de 500 à
2500 Hz. **Présence** relève ou abaisse les aigus, de −6 à +10 dB.
**High-pass** (passe-haut) coupe les graves en dessous de 100 à 300 Hz, par exemple le
ronflement ou les bruits de pas, ou est désactivé.

Si vous avez configuré un manipulateur sous *Paramètres > Manipulateur CW*, une
quatrième colonne apparaît à droite : **CW WPM** règle la vitesse du
manipulateur, de 5 à 60 mots par minute.

**ANT TX** se trouve dans la barre latérale au-dessus de Mode dès que votre
Pluto a deux émetteurs (firmware `2r2t`) et que l'émission est autorisée. Vous choisissez *ANT TX1* ou
*ANT TX2*, et StyXmtr retient le choix pour chaque bande, indépendamment de
l'antenne de réception. La bascule ne se fait que hors émission. Si un
changement de bande demande l'autre émetteur, StyXmtr bascule juste avant la
prochaine mise en émission. L'émetteur qui ne sert pas reste complètement
fermé (−89,75 dB). L'affichage de puissance est étalonné pour TX1 ; mieux vaut
mesurer une fois si TX2 fournit la même chose. Cela aussi demande le mode 2R2T.

### 7.3 Section Audio

Cette section est une petite table de mixage pour votre microphone.

À gauche se trouve le **Microphone** avec son indicateur de niveau.
**+20 dB** aide les microphones peu sensibles, et le **Gain** à côté va de
−20 à +30 dB.

À côté se trouve l'**Égaliseur**, avec une coupure des graves et onze
bandes de ±12 dB chacune, entre le microphone et l'émetteur. Vous enregistrez
vos réglages comme **preset** sous un nom, les rappelez ou les supprimez. Le
preset *Flat* met toutes les bandes à 0 dB et ne peut pas être écrasé. La liste
affiche le preset en vigueur, même après un redémarrage. Si vous touchez
ensuite un curseur, elle affiche de nouveau « – Preset – ».

Le curseur **Low**, à gauche de l'égaliseur, est la coupure des graves, un
filtre doux contre les bruits de pas et de choc, de 50 à 300 Hz (50 signifie
arrêt). Il ressemble à **High-pass** de la section Émission, mais il se trouve
ailleurs. Low agit au début du chemin du microphone, avant le gain et le VOX.
Ainsi, les pas, les coups sur la table ou le ronflement ne déclenchent plus le
VOX, et Monitor et Recording entendent aussi la coupure. Low appartient au jeu
AF, chaque microphone a donc sa propre valeur. Le high-pass se trouve plus loin,
dans la chaîne d'émission avant le compresseur, et coupe de façon raide. Pour
ce que vous émettez, il suffit en général à lui seul : avec un high-pass à
150 Hz et TBW *MID* à partir de 300 Hz, un Low sous 300 Hz ne change presque
rien au signal émis. Les bandes de 100 à 280 Hz ne coupent rien ; elles ne
font que relever ou abaisser leur zone.

À droite de la liste des presets se trouve **Monitor**. Vous entendez alors
votre micro sur la sortie audio tel qu'il partirait : après Mic NR, l'égaliseur
et le gain. Vous réglez ainsi l'égaliseur sans passer en émission. Prenez un
casque, sinon le haut-parleur provoque un larsen dans le micro. Le volume AF
s'applique aussi au monitor. Il est éteint après chaque démarrage.

À droite de l'égaliseur se trouve la **VOX**. Elle passe d'elle-même en émission quand vous
parlez, vous n'avez donc besoin d'aucune touche. **Seuil** fixe le niveau à
partir duquel cela se produit (−70 à 0 dBFS). **Délai** maintient le PTT
jusqu'à 2 secondes après le dernier son, pour qu'il ne retombe pas pendant
les courtes pauses. **Anti-VOX** évite que l'autre station, sortant du
haut-parleur, déclenche la VOX. Pour cela, StyXmtr compare ce qui entre dans
le microphone avec ce qui sort du haut-parleur. Plus vous réglez l'anti-VOX
haut (0 à 100 %), plus votre voix doit nettement dominer le son de réception.
0 le désactive.

Tout à droite se trouvent les boutons **RX Mute**, **Roger beep** et **CW ID**. StyXmtr les fournit tous trois lui-même, pas le Pluto. **RX Mute** baisse la réception sur QO-100 pendant l'émission, et **Prof. mute** règle de combien : 100 % signifie silence. Sur les bandes directes, la réception est de toute façon entièrement coupée pendant l'émission. **Roger beep** ajoute une courte tonalité Quindar au relâchement du PTT, en USB et LSB, et **Niveau bip** en règle le volume, de −60 à 0 dB (par défaut −10 dB). **CW ID** envoie à la place votre propre indicatif en Morse, en tonalité de 650 Hz et à la vitesse réglée sous *Manipulateur CW* en WPM. L'indicatif vient de *Paramètres > Radio* ; sans indicatif, le bouton reste grisé. La CW ID a son propre **Niveau ID**. Le PTT reste enfoncé jusqu'à ce que l'indicatif soit parti, un peu plus de trois secondes pour six caractères à 20 WPM. Si vous rappuyez sur le PTT avant, StyXmtr interrompt la CW ID. Tant que le Roger beep ou la CW ID partent encore après le relâchement, le bouton PTT affiche **PTT Roger-Peep** ou **PTT CW-ID**. Ensuite il affiche de nouveau **PTT**. Un seul type à la fois : activez **CW ID** et **Roger beep** s'éteint, et inversement. Chaque curseur se trouve sous son bouton. Avec la VOX, il n'y a ni roger beep ni CW ID.

Tout ce qui se trouve dans cette section appartient au jeu AF actif (paragraphe
4.1) : +20 dB, gain, égaliseur avec coupe-bas et preset, VOX avec seuil, délai
et anti-VOX, RX-Mute avec sa profondeur et Roger-Peep et
CW-ID, chacun avec son niveau. Le titre
indique quel jeu s'applique, par exemple *Audio (jeu AF 1)*. Quand vous
basculez, StyXmtr range les valeurs avec l'ancien jeu et reprend celles du
nouveau. Un jeu jamais utilisé commence avec les valeurs en vigueur à ce moment.

Vous choisissez haut-parleur et microphone des deux jeux dans *Paramètres >
Audio*.

### 7.4 Réglages retenus

StyXmtr retient presque tout pour le démarrage suivant : fréquence, mode,
réception, émission, microphone, VOX, égaliseur, sections ouvertes et
position de la fenêtre. Seuls AF Mute, Mic Mute et l'aide au réglage sont de
nouveau désactivés après le démarrage. StyXmtr ne retient pas non plus RADE : si vous le quittez en RADE ou RADE V2, il démarre en USB la fois suivante.

### 7.5 Section Voice-Keyer

Le voice-keyer a huit mémoires, M1 à M8. Avec **●**, vous enregistrez, jusqu'à
30 secondes, et un second clic termine l'enregistrement. Un clic sur la
mémoire l'émet aussitôt. Avec **Répéter**, elle repasse sans fin, avec une
**Pause** de 1 à 120 secondes entre deux passages. Un clic pendant l'émission
l'interrompt.

Le voice-keyer enregistre le signal audio tel que le PC le fournit. StyXmtr ne
le traite pas en chemin : ni les +20 dB, ni le gain, ni l'égaliseur
n'agissent sur l'enregistrement. Ce n'est qu'à l'émission qu'il prend la place
du microphone et passe par les mêmes réglages que votre voix. Si vous modifiez
plus tard l'égaliseur, les enregistrements mémorisés sonnent donc aussi
différemment, sans que vous ayez à les refaire.

Les enregistrements sont stockés sous `m1.wav` à `m8.wav` dans le dossier
`VoiceKeyer` à côté de `StyXmtr.ini`, c'est-à-dire `~/StyXmtr/VoiceKeyer`,
sous Windows `C:\Users\<nom>\StyXmtr\VoiceKeyer`. Si vous avez déjà
enregistré avec une version antérieure, StyXmtr y copie ces enregistrements
une fois, au premier démarrage. L'ancien dossier reste tel quel.

Chaque enregistrement est un fichier WAV : PCM, mono, 16 bits, 16 kHz. Dans ce
format, vous pouvez aussi déposer vos propres annonces dans le dossier, par
exemple depuis un éditeur audio, sous le nom de la mémoire, donc `m3.wav` pour
M3. StyXmtr affiche un fichier dans un autre format comme une mémoire vide et ne
le joue pas.

### 7.6 Section FreeDV : RADE

RADE est la voix numérique de FreeDV. Un réseau de neurones emballe votre voix
dans un signal de données et la déballe de nouveau à la réception. Choisissez
**RADE** ou **RADE V2** et parlez comme en BLU. Les deux côtés doivent
utiliser la même version.

**Remarque :** FreeDV a publié RADE V1 et V2 comme formes d'onde
définitives en décembre 2026. StyXmtr calcule avec rade_c 2.0.0, la version C
officielle. StyXmtr n'a pas encore été vérifié face au FreeDV 3.0 final, car ce
programme n'est pas encore sorti.

En réception, la section indique si RADE est accroché, ainsi que l'écart de
fréquence et le rapport signal/bruit. RADE a besoin de nettement plus de
puissance qu'une tonalité pour passer sûrement.

RADE V2 ne s'accroche que si le signal est au plus à environ 31 Hz de la
fréquence attendue. S'il est plus loin, jusqu'à environ 90 Hz, la section
affiche *désaccordé, VFO plus haut* ou *désaccordé, VFO plus bas*. D'origine,
**AFC** aide ici, le bouton sous **RADE V2** : la réception saute une fois de
60 Hz vers le signal et s'accroche en général après environ deux secondes. Si
cela échoue en trois secondes, ou à la fin du passage, elle revient. Le VFO et la fréquence d'émission
ne bougent pas, et l'écart affiché est l'écart réel. Votre correspondant vous
entend donc toujours décalé d'autant, jusqu'à ce que l'un de vous corrige
l'accord. Sans AFC, tournez le VFO dans le sens indiqué jusqu'à ce que RADE
s'accroche. À partir d'environ 94 Hz
d'écart, V2 peut s'accrocher sur une mauvaise porteuse, et la voix devient
incompréhensible. Sur QO-100, la correction par balise garde en général l'écart
bien en dessous.

RADE V2 transmet aussi l'indicatif avec la voix, comme FreeDV 3.0. StyXmtr
envoie l'indicatif saisi sous *Paramètres > Radio*, ou à défaut
l'indicatif enregistré. Un indicatif modifié s'applique à la prochaine
connexion au Pluto. Jusqu'à huit caractères tiennent dans un cycle d'environ
4,5 s ; les plus longs, comme VE3/KG6AOV/MM, en demandent deux. Un indicatif
reçu s'affiche dans une liste de la section FreeDV, avec l'heure (UTC) et la
fréquence de la station correspondante, comme dans Transcription. La ligne la
plus récente est en bas, et **Clear** vide la liste. Une nouvelle ligne
apparaît pour un autre indicatif ou une nouvelle transmission. L'indicatif
s'affiche aussi 30 secondes au-dessus du spectre, sur la fréquence de la
station correspondante, comme avec QTOC. Un clic dessus y règle le VFO. RADE V1
ne transmet pas d'indicatif.

Sur QO-100, RADE et RADE V2 vous amènent sur la fréquence d'appel
10489,640 MHz, sur le VFO A et sans split. Si vous quittez en RADE le segment
DIGI du plan de bande (10489,580 à 10489,650 MHz), le mode repasse en USB.
Sous *Paramètres → Radio*, vous pouvez autoriser FreeDV sur tout le
transpondeur NB.
Au-dessus de la cascade, la bande des spots affiche le repère **FreeDV**. Un
clic dessus règle 10489,640 MHz et active RADE V2 à l'origine. Vous pouvez masquer le repère
sous *Paramètres > Repères fréq.* Si vous avez désélectionné RADE et RADE V2
dans *Paramètres > Apparence*, la section FreeDV et son bouton disparaissent. Le
repère ne fait alors plus que régler la fréquence.


### 7.7 Section Recording

Recording existe dans les deux dispositions. La section a deux lignes : le
son en haut, I/Q en dessous.

**● Record** enregistre la réception telle qu'elle arrive.
L'enregistrement commence tout de suite, un second clic l'arrête. Tant qu'il
tourne, le bouton montre depuis combien de temps. Le fichier porte la date et
l'heure en UTC et la fréquence en kHz, par exemple
`20261125_143012UTC_10489750kHz.wav`. StyXmtr n'en remonte pas le niveau,
et le volume n'agit que sur le haut-parleur : à 10 %, l'enregistrement est
aussi fort qu'à 100 %.

Pendant que vous émettez, Record enregistre aussi votre micro, tel qu'il
part : après Mic NR, l'égaliseur, le gain et Mic Mute. Le voice keyer et Play
se retrouvent aussi dans le fichier. Réception et micro sont mélangés sur une
seule piste. Via QO-100, vous vous entendez donc deux fois, en direct puis
environ un quart de seconde plus tard depuis le satellite. Dans les modes
données, Record n'enregistre que la réception, et l'enregistrement I/Q ne
contient jamais le micro.

**▶ Play** émet tout de suite le dernier enregistrement. Avec **File …**,
vous choisissez à la place un autre fichier WAV ou MP3, que Play émet ensuite.
Pendant la lecture, le bouton montre combien de temps il reste. Un second
clic, le PTT ou la VOX l'interrompent.

La lecture prend le même chemin que le Voice-Keyer. Le PTT passe en émission
et le fichier prend la place du microphone. Il passe par l'égaliseur,
Mic Mute et les réglages d'Émission. Seuls +20 dB et le gain du microphone ne
s'appliquent pas, car le fichier est déjà à plein niveau. En USB-D, LSB-D,
CW-D et CW-R-D, Recording n'émet pas, ni pendant que le Voice-Keyer émet.

Vous fixez dossier et format sous *Paramètres > Audio* (paragraphe 10). Sans
autre choix, les enregistrements se trouvent dans le dossier
`StyXmtr/Aufnahmen` de votre dossier personnel. StyXmtr enregistre le MP3 à
64 kbit/s mono.

**La ligne I/Q.** En dessous, StyXmtr peut enregistrer tout le spectre que le
Pluto échantillonne, pas seulement le son. Plus tard, vous le relisez comme en
direct. C'est aussi ainsi que fonctionne Data (IQ) Recording dans SDR Console.

**● IQ Record** lance l'enregistrement, un second clic l'arrête. À côté
s'affichent la taille et le nombre de parties. Le fichier va dans le même
dossier que les enregistrements audio et porte la date, l'heure UTC et le
centre du spectre, par exemple `20261125_143012UTC_10489750kHz_IQ.wav`. Il a
deux canaux, I et Q, et passe en RF64 au-delà de 4 Go. À 1,344 MS/s, il faut
environ 19 Go par heure en 16 bits. Avec découpage, les fichiers s'appellent
`_001`, `_002` et ainsi de suite. Si le disque ne suit pas, la ligne signale
des blocs perdus.

**▶ IQ Play** lit le dernier enregistrement I/Q, **IQ File …** en choisit un
autre. Le fichier prend alors la place du Pluto. Cascade, démodulation, filtres
et S-mètre fonctionnent comme en direct, et vous accordez librement dans
l'enregistrement. IQ Play enchaîne seul les enregistrements découpés. Le bouton
affiche le temps restant. À la fin, ou après un second clic, StyXmtr revient au
Pluto, sur la fréquence d'avant.

Il y a quelques limites. IQ Play a besoin du Pluto branché, car c'est lui qui
donne la cadence, et l'enregistrement doit avoir le même débit
d'échantillonnage. Pendant la lecture, StyXmtr n'émet pas et n'enregistre rien
de nouveau. Si le rig tourne sur un autre ordinateur du réseau, comme le Pi près
de la parabole, il n'y a pas de ligne I/Q. StyXmtr lit aussi d'autres fichiers WAV
avec I et Q si la fréquence centrale figure dans le nom, par exemple
`10489.550MHz` ou `10489550kHz`.

### 7.8 Section HamDRM : émettre et recevoir des images et des fichiers

HamDRM est de la SSTV numérique, telle que l'utilisent EasyPal et QSSTV. L'image
arrive soit exactement comme elle a été émise, soit avec des trous que vous
pouvez redemander. Il n'y a pas de bruit dans l'image comme en SSTV analogique.
La section a trois colonnes : Émettre avec, À émettre et Image actuelle.
De petits fichiers peuvent aussi passer par là.

**Remarque :** HamDRM est expérimental. L'émission est testée via QO-100. Une image, un message et un
fichier sont arrivés complets par un WebSDR. L'échange avec EasyPal et QSSTV est
testé sur ordinateur. La réception et la demande de segments avec une deuxième
station sur l'air restent à tester.

![La section HamDRM. À gauche les réglages d'émission, à droite une image en cours de réception.](images/fr/hamdrm.png)

**Recevoir.** Réglez USB-D. Dans le segment numérique de QO-100, *Mode Follow Bandplan*
(section 5.1) s'en charge. USB convient aussi, mais coupez-y NR et Auto notch, les deux
nuisent au signal. **REQ Auto** n'émet qu'en USB-D et LSB-D.
**Receive** lance la recherche. StyXmtr reconnaît lui-même le mode, la QAM et la
largeur. À droite de l'image, une barre montre chaque segment déjà arrivé. L'indicatif,
le nom du fichier et les données du signal figurent dans le même cadre que l'image,
à sa droite. Si l'autre
station émet sans RS, l'image apparaît au fil de la réception, d'abord floue,
puis nette. **Large** la montre en grand dans sa propre fenêtre.
Quand tout est arrivé, « complet » s'y affiche, et la barre est entièrement
verte. Avec RS, c'est le cas avant même le dernier segment.

**Folder** passe de l'image à la liste des images et fichiers reçus. Un clic sur une
entrée l'affiche, un autre sur Folder revient sans rien choisir. Les fichiers se
trouvent dans le dossier `HamDRM`, à côté des enregistrements (section 7.7). Un
double-clic sur l'image l'ouvre. StyXmtr compose le nom du
fichier avec l'heure, la fréquence et l'indicatif. Ce qui n'est ni une image ni un
fichier autorisé est rejeté. Pendant que vous émettez, la réception s'interrompt. Receive est
actif après l'installation : attendre ne coûte presque pas de calcul, et vous ne manquez
aucune émission. Si vous le coupez, il reste
coupé au prochain démarrage du programme. Le **Preset** pour ordinateurs peu puissants le
coupe aussi.

**Émettre.** **Add …** ajoute des images à la liste ; celles qui sont cochées
sont émises. Les deux listes montrent un petit aperçu de chaque image, et
l'extension pour les fichiers. StyXmtr réduit d'abord les images et affiche la durée d'émission dans la
touche **Send**. Send les émet l'une après l'autre, **Stop** arrête aussitôt.
Ce qui a été émis est décoché, et le prochain Send ne l'émet pas une seconde fois.
Si vous réglez un délai sous **Repeat**, les coches restent et la série recommence
après ce délai, jusqu'à ce que vous appuyiez sur Stop. D'origine, Repeat est sur
« Arrêt ». Si Receive est actif et qu'une image est en
train d'arriver, elle attend la fin.

Pendant l'émission, une barre rouge se trouve à droite dans le cadre de la liste. Pleine au
début, elle se vide jusqu'à ce que tout soit parti. À côté, vous lisez la quantité à
émettre, ce qui est déjà parti, la durée de l'émission et le temps restant.

Pour émettre, StyXmtr a besoin de votre indicatif dans les paramètres.
L'émission se fait en USB-D ou LSB-D. Dans un autre mode, **Send** est bloqué et
StyXmtr en donne la raison en dessous. Le micro et le roger beep restent coupés. Si une image dure plus
longtemps que ne le permet la minuterie PTT (5 minutes en usine), StyXmtr bloque
l'émission. Vous choisissez vous-même la fréquence ; StyXmtr ne limite pas HamDRM à
une partie du plan de bande.

| Choix | Effet |
|---|---|
| Mode | A est le plus rapide, B supporte mieux les trajets multiples, E le mieux |
| QAM | 4 passe le plus sûrement et suffit à partir de presque 6 dB de S/N. 16 et 64 sont plus rapides, mais demandent plus : 16 à partir de 11 dB, 64 à partir de 16 dB, chaque fois en mode A |
| Width | largeur du signal, 2,3 ou 2,5 kHz |
| RS | protection sur toute l'image. RS1 remplace jusqu'à 12 % de segments perdus, RS2 25 %, RS3 37 %, RS4 50 %. En contrepartie, l'émission dure plus longtemps |
| Size | grand côté de l'image, de 320 à 1280 pixels. Les images plus petites restent telles quelles. En 1280 pixels, une image prend longtemps : un peu plus de sept minutes en 4-QAM, donc plus que ce que permet la minuterie PTT d'origine, et un peu plus de trois minutes en 16-QAM, en mode A avec RS1 et *Normal* |
| Quality | *High* est plus beau et prend plus de temps |

En usine, le réglage est A, 4-QAM et RS1. Une image typique de 320 pixels prend
ainsi un peu moins d'une minute.

StyXmtr envoie toujours les petites images sans RS, même si RS est choisi. Avec
RS, EasyPal n'affiche souvent pas des émissions aussi courtes. Avec RS1 en mode A,
la limite est d'environ 3 ko en 4-QAM, 8 ko en 16-QAM et 12 ko en 64-QAM. S'il
manque quelque chose, **Resend** aide.

Surveillez le niveau. Le signal a des pointes élevées et ne supporte pas la
saturation. Si la section signale que l'ALC ou le limiteur agit, baissez la
puissance. Sur QO-100, la règle habituelle s'applique : pas plus fort que la
balise.

Sur QO-100, émettez en USB-D. En LSB-D, votre signal se trouve sous la fréquence
réglée, et qui écoute là en USB ne reçoit rien. Pour le mode A en 4-QAM, l'autre
station a besoin de presque 6 dB de S/N ; sur l'air, une image est arrivée complète
à 7 dB. Sur QO-100, prenez de préférence 4-QAM : pour 64-QAM, votre signal devrait
être plus fort de plus de 10 dB et dépasserait alors le plus souvent la balise.

**Lire sa propre émission.** QO-100 est un satellite duplex, vous pouvez donc vous
regarder. Cochez **Lire ma propre émission** et activez Receive. Pendant l'émission,
« Image actuelle » montre ce qui revient du satellite, avec segments et S/N. Vous
réglez ainsi la puissance : si le S/N est juste suffisant, augmentez un peu, mais
restez sous la balise. Rien n'est enregistré. S'il y avait avant une image avec des
trous, elle est de nouveau là après l'émission. Sur les autres bandes, la case est
sans effet. Le S/N est celui de votre station ; chez l'autre, il peut différer.

**Conseil.** Après une émission lue, StyXmtr sait avec quelle force vous revenez de
QO-100. Sous « Émettre avec », il propose le procédé le plus rapide qui passe encore
sûrement. **Apply** règle Mode, QAM et RS en conséquence. Rien ne change tout seul.

| S/N | Conseil |
|---|---|
| moins de 8 dB | A, 4-QAM, RS2, le signal est faible |
| de 8 à 14 dB | A, 4-QAM, RS1 |
| de 14 à 19 dB | A, 16-QAM, RS1 |
| à partir de 19 dB | A, 64-QAM, RS1 |

Cela comprend 3 dB de réserve. Si vous changez la puissance ou la bande, la mesure ne
vaut plus et StyXmtr en demande une nouvelle. Si l'autre station reçoit moins bien que
vous, prenez plutôt un cran en dessous.

**Fichiers.** En plus des images, **Add …** accepte `.txt`, `.adi`, `.csv`, `.gpx` et
`.pdf`. Ils partent tels quels ; Size et Quality ne concernent que les images.
Surveillez la durée : 20 ko demandent déjà environ une minute et demie en A et
4-QAM.

Les fichiers reçus figurent dans la liste avec leur extension et se trouvent dans
le dossier `HamDRM/Files`. StyXmtr les enregistre seulement et ne les ouvre jamais.
Un fichier vient d'une station étrangère, regardez-y donc de près avant de
l'ouvrir. EasyPal et QSSTV acceptent les cinq types. EasyPal affiche
lui-même les textes et peut ouvrir aussitôt les autres fichiers avec le programme
associé.

**Messages.** À droite de l'image actuelle, vous écrivez de courts textes, par exemple
« 599, merci pour l'image, 73 », jusqu'à 200 caractères. Si la fenêtre est trop étroite,
les messages se placent sous les trois colonnes. **Send**, près du champ, émet le
texte une fois. Même une phrase demande un peu plus de
20 secondes, car le préambule et l'en-tête ont toujours la même durée. Vos propres
messages figurent dans la liste avec votre indicatif, en caractères atténués. Le plus
récent est en haut, et la barre de défilement mène aux plus anciens. **Stop**, sous À émettre, interrompt ; le
texte reste alors dans le champ.

**Émettre avec Entrée.** Si vous appuyez sur Entrée dans le champ, StyXmtr n'émet le
message que sur une fréquence libre. Libre signifie : depuis 3 secondes, aucun
signal de ce mode n'arrive et le S/N dans le filtre est inférieur à 3 dB. Si la
fréquence est occupée, le texte reste dans le champ et un avis s'affiche dessous.
StyXmtr ne remarque pas ainsi un signal très faible, écoutez donc aussi vous-même.
**Send** émet toujours tout de suite.

EasyPal affiche vos messages, et ce qui part de là avec *Send Text* apparaît dans
StyXmtr. Les lettres accentuées arrivent correctement. Les écritures qu'EasyPal ne
connaît pas, comme le cyrillique, ne sont lues que par StyXmtr. Les messages reçus
sont aussi enregistrés en `.txt` dans `HamDRM/Files`. La liste, elle, est vide après
la fermeture du programme.

**Segments manquants.** Si votre image a des trous, **REQ Missing** les
demande à la station émettrice. StyXmtr passe pour cela brièvement en émission. Jusqu'à l'arrivée du renvoi,
l'image et la barre restent affichées avec leurs trous. À l'inverse, **Resend** apparaît quand une autre
station a besoin de segments d'une de vos images, avec l'indicatif, le nombre et
la durée en dessous. Si plusieurs stations demandent, StyXmtr réunit les demandes et
un seul renvoi les sert toutes. Sans la case
**REQ Ack Auto**, StyXmtr ne renvoie jamais rien de lui-même.

**Plusieurs images avec des trous.** Si une station envoie plusieurs images à la suite,
attendez la fin de la série, puis cliquez une fois sur **REQ Missing**. StyXmtr demande
l'une après l'autre toutes les images incomplètes, chacune une fois, en commençant par
la dernière entendue. Cela marche aussi quand la dernière image est complète. Le nombre
d'images encore incomplètes s'affiche à côté du bouton. Avant chaque nouvelle demande,
StyXmtr attend le renvoi et affiche le compte à rebours ; **Stop** l'annule. Sans
réponse, il passe à l'image suivante après environ 20 secondes. Si vous changez de
fréquence ou de mode, ou si vous fermez la section, StyXmtr cesse de demander. Avec
**REQ Auto**, tout cela se fait sans clic. StyXmtr garde en mémoire les huit derniers
transferts tant que Receive reste actif, et ne demande que les images de la dernière
heure sur la même fréquence.

**REQ Auto.** Avec cette case, StyXmtr demande les segments
manquants sans clic. Après la fin de l'émission, il attend 5 à 8 secondes et
affiche le compte à rebours ; **Stop** l'annule. L'attente varie un peu à chaque
fois, pour que plusieurs stations n'émettent pas en même temps. Deux demandes au
plus partent par image, la seconde au plus tôt après environ 20 secondes si rien de
nouveau n'est arrivé. Si vous avez changé de fréquence entre-temps, StyXmtr n'émet pas.
Écoutez tout de même la fréquence : StyXmtr n'y reconnaît que HamDRM, pas un contact
en SSB. Ne cochez la case que lorsque vous êtes à la station. Elle est décochée à
chaque démarrage.

**REQ Ack Auto.** Avec cette case, StyXmtr envoie les segments demandés
sans clic sur **Resend**. Il attend que personne n'émette en HamDRM pendant 10
secondes, pour que toutes les stations puissent demander et qu'un seul renvoi les
serve toutes. Le compte à rebours s'affiche sous **Send** ; **Stop** l'annule.
StyXmtr renvoie au plus trois fois par image, ensuite vous décidez avec **Resend**.
Cela ne marche qu'avec Receive actif et sur la fréquence où l'image est partie. Là
aussi, écoutez la fréquence et ne cochez la case que lorsque vous êtes à la station.
Elle se décoche quand vous fermez la section HamDRM et à chaque démarrage.

**Autotest.** Il permet d'essayer REQ et Resend via QO-100 tout seul. Cochez une
image dans la liste, activez **Receive**, **Autotest**, **REQ Auto** et **REQ Ack
Auto**, puis appuyez sur **Send**. StyXmtr traite alors votre émission comme celle
d'une autre station et en jette exprès un morceau à la réception. L'image elle-même
part complète. Ensuite, il demande le morceau manquant, entend sa propre demande via
le satellite et renvoie le morceau. Sans les deux cases, cliquez vous-même sur **REQ
Missing** et **Resend**. Avec des fichiers, cela marche de la même façon.

StyXmtr émet pour cela jusqu'à trois fois : écoutez donc d'abord la fréquence. Rien
n'est enregistré, pas même dans la liste des images reçues. Si StyXmtr entend une
autre station, le test s'arrête. Il ne marche que sur QO-100, et la case est
décochée quand vous fermez la section et à chaque démarrage. Le test ne montre pas
ce qui se passe quand plusieurs stations demandent en même temps. Le test a besoin du
duplex : si la radio est réglée sur *Simplex* (section 3.1), la case est bloquée.

**Messages pendant l'autotest.** Si vous envoyez un message avec l'autotest activé,
il apparaît deux fois dans la liste avec votre indicatif : en caractères atténués, tel
qu'il est parti, et en caractères normaux, tel qu'il est revenu du satellite. StyXmtr n'y met pas de trou.

Le renvoi est possible pour les huit dernières images depuis le démarrage du
programme. Laissez Receive actif jusqu'à ce que l'image soit complète : si vous
le coupez, les segments déjà reçus sont perdus.

### 7.9 Section ALT-Modem : plus vite ou avec moins de signal

ALT signifie **Adaptive LDPC Transfer**. C'est un mode propre à StyXmtr pour les images,
les petits fichiers et les messages. LDPC est une protection contre les erreurs que la
télévision par satellite utilise aussi : l'émetteur ajoute assez d'informations pour que
le récepteur recalcule lui-même les parties perturbées. « Adaptive » veut dire que vous
choisissez entre six niveaux, de lent et sûr à rapide. L'avantage : avec le même signal,
une image part environ deux fois plus vite qu'avec HamDRM. Ou bien vous passez encore là où HamDRM
ne suffit plus.

**Remarque :** l'ALT-Modem est expérimental, et l'autre station a aussi besoin de
StyXmtr. EasyPal et QSSTV ne le comprennent pas. Trois des six niveaux sont testés
via QO-100. À puissance égale, QPSK y arrivait encore complet quand HamDRM avait
déjà des trous. La demande de parties manquantes et les messages y ont fonctionné
dans l'autotest ; ni l'une ni les autres ne sont encore testés avec une seconde
station.

Le procédé est ouvert. Le chapitre 17 décrit exactement comment le signal est
construit, pour que d'autres programmes puissent aussi l'émettre et le lire.

![La section ALT-Modem. Elle est disposée comme HamDRM, avec seulement quatre choix à gauche.](images/fr/alt_modem.png)

La section est disposée comme HamDRM (section 7.8) et s'utilise de la même façon :
**Receive**, la liste à émettre, **Folder**, **Large**, **Repeat**, la lecture de sa propre
émission, **Autotest**, **REQ Missing**, **REQ Auto**, **Resend**, **REQ Ack Auto** et les messages. Ici aussi : USB ou
USB-D, NR et Auto notch coupés, et jamais plus fort que la balise.

**Lire ma propre émission** montre, pendant que vous émettez via QO-100, ce qui
revient du satellite : image, segments et S/N. Vous voyez ainsi si votre puissance
suffit, et StyXmtr peut ensuite vous recommander un niveau adapté.

**Autotest** sert à s'exercer quand aucune autre station n'est disponible. Votre
propre émission compte alors comme celle d'une autre station, et un morceau des
images et des fichiers est perdu exprès à la réception. Ce morceau est si grand que
même les blocs de réserve ne le remplacent pas. Vous essayez ainsi REQ et Resend tout
seul. Pour les liaisons normales, laissez la case décochée. Les étapes se trouvent à
la section 7.8.

Par rapport à HamDRM, seuls ces points changent :

* **Mode** remplace Mode, QAM et Width et ne vaut que pour votre propre émission. En
  réception, vous n'avez rien à régler : StyXmtr reconnaît lui-même le niveau. Chaque bloc
  porte pour cela son propre identifiant. L'autre station peut donc changer de niveau à
  tout moment, et vous pouvez aussi prendre une émission en cours de route. Vous redemandez
  ensuite les blocs précédents.
* **Reserve** ajoute des blocs supplémentaires à la fin de l'émission. Un bloc est un
  morceau de l'image ; il dure de 2 à 9 secondes selon le niveau. Chaque bloc de réserve
  remplace n'importe quel bloc perdu en route, par exemple à cause d'une brève
  perturbation. Une image arrive ainsi souvent complète sans que personne ait à redemander
  quoi que ce soit. D'origine, c'est 10 %, soit un bloc pour une image de 12 ; avec 20 %,
  il y en a deux. *off* supprime la réserve. Les messages, les renvois et, à 10 %, les
  images de moins de cinq blocs partent sans réserve.
* L'autre station peut se trouver jusqu'à 320 Hz à côté de votre fréquence, contre 140 Hz
  avec HamDRM. Votre filtre de réception doit bien sûr laisser passer le signal. C'est le
  cas de FIL 0 en USB-D.
* La réception compte en ko au lieu de segments. La barre divise le fichier en parts égales.
* Pendant l'émission, une barre rouge à droite de la liste montre ce qui reste à envoyer.
  Elle est pleine au début et vide à la fin. À côté, vous lisez la quantité de données,
  ce qui est déjà parti, la durée et le temps restant, comme dans l'image ci-dessous.
* Les messages partent vite : avec QPSK 1/2, une phrase courte demande un peu plus de
  2 secondes, un texte de 200 caractères un peu plus de 4 secondes. Avec HamDRM, il faut
  environ 20 secondes.
* Les parties manquantes partent d'elles-mêmes un niveau plus sûr que l'image. Le niveau
  rapide était visiblement trop rapide.
* Une image se forme en deux étapes : vous voyez tôt le motif entier, encore flou.
  Puis il devient net de haut en bas, bande par bande, en huit bandes à 640 × 480
  pixels. S'il manque une partie, seule la bande concernée reste floue.
* L'ALT-Modem utilise pour cela son propre format d'image. À 640 pixels, il demande en
  moyenne environ deux fois moins de données que JPEG 2000 avec HamDRM. Une version plus
  ancienne de StyXmtr ne sait pas lire ces images ; mettez donc les deux stations à la
  même version.
* **REQ Auto** n'attend que 4 à 7 secondes et **REQ Ack Auto** 9 secondes, car
  l'ALT-Modem remarque une autre émission plus vite que HamDRM.
* Ce que vous recevez se trouve dans le dossier `ALT-Modem`. StyXmtr enregistre les
  images de son propre format en PNG, les très grandes en JPEG, pour que tout programme
  puisse les ouvrir.

![Une émission est en cours. À droite de la liste, la barre rouge se vide ; à côté figurent les quantités et les durées.](images/fr/alt_modem_tx.png)

| Mode | Conseillé pour un S/N | Durée d'une image de 640 × 480 pixels, *Normal* |
|---|---|---|
| BPSK 1/2 | sous 2,3 dB | 1:40 min |
| QPSK 1/2 | dès 2,3 dB | 0:50 min |
| QPSK 3/4 | dès 5,4 dB | 0:35 min |
| 8PSK 2/3 | dès 8 dB | 0:25 min |
| 16APSK 2/3 | dès 10,3 dB | 0:20 min |
| 16APSK 3/4 | dès 12 dB | 0:20 min |

Les durées sont sans réserve ; les 10 % d'origine ajoutent le plus souvent un bloc à une telle image. Ce sont des moyennes. Selon le motif, il faut deux fois moins de temps ou
presque le double. Les valeurs de S/N comprennent 2 dB de réserve. Sous −0,8 dB, même BPSK 1/2 n'est plus sûr, et
seule une puissance plus élevée aide. À l'origine sont réglés QPSK 1/2, 10 % de réserve, 640 pixels et *Normal*. Si vous
lisez votre propre émission via QO-100, StyXmtr propose ensuite le bon niveau, et
**Apply** le règle.

**Ce que signifie l'offset en Hz.** En réception, une valeur comme *+25 Hz* figure à côté de
Mode et de S/N. L'ALT-Modem émet toujours autour de 1550 Hz dans l'audio. Si un signal
arrive à 1575 Hz, StyXmtr affiche +25 Hz. En USB, le signe plus signifie que l'autre
station se trouve plus haut que votre fréquence de réception. StyXmtr le mesure sur les
symboles connus que contient chaque bloc. La valeur se renouvelle donc à chaque bloc lu
sans erreur, puis reste affichée.

Elle contient tout ce qui écarte les deux stations : la fréquence d'émission de l'autre
station, votre propre fréquence de réception avec le RIT, et le reste de dérive du LNB que
laisse la correction par la balise. L'offset ne dit pas laquelle des deux est décalée. Vous
n'avez rien à retoucher : jusqu'à ±320 Hz, le récepteur le corrige lui-même.

Si vous lisez votre propre émission via QO-100, l'autre station n'entre plus en compte.
Avec RIT et XIT coupés et la balise verrouillée, vous voyez pour l'essentiel votre propre
erreur d'émission. **QTOC** (section 7.1) permet de la mesurer et de l'étalonner avec précision.

## 8. QO-100 : balise et balise multimédia

### 8.1 Section Synchro balise

Le LNB de votre parabole se déplace avec la température, parfois de plusieurs
kHz. Sans parade, toutes les stations dériveraient lentement dans la cascade.
StyXmtr cherche donc, après l'ouverture, les balises du transpondeur et suit
la balise centrale. Il mesure de combien elle s'écarte de sa valeur nominale de
10489,750 MHz et retire cet écart en réception, comme un GPS qui recale sans
cesse sa position sur un phare.

Outre la dérive de l'oscillateur local (LO) du LNB, d'autres écarts de fréquence
apparaissent sur le trajet de transmission. StyXmtr les compense de la même
manière :

* **Vieillissement de l'OCXO dans le transpondeur du satellite :** il décale la
  fréquence d'environ -170 Hz (état 12/2026) par rapport à la valeur nominale de
  8089,50 MHz.
* **Décalage Doppler :** le satellite se déplace lentement autour de sa position
  nominale. Cela donne environ ±30 Hz, avec une période d'un jour sidéral.

*Source : Hans J. Hartfuss - DL2MDQ*

À gauche, vous voyez la **Balise centrale** en spectre et cascade. Si la
recherche se trompe, cliquez sur la balise. Elle est alors *fixée*, et **Auto**
la libère de nouveau. StyXmtr le retient pour chaque radio séparément.
**Décoder** ouvre le texte de balise (paragraphe 8.2). Au milieu, **Écart**
montre l'écart mesuré sur les 5, 15 ou 60 dernières minutes.

À droite figure l'**État** : *recherche*, *verrouillée* ou *perdue,
maintenue*. En dessous suivent l'écart, la dérive en Hz par minute, la marge
de porteuse, la qualité et le nombre de mesures. Si *Suivi fin* indique
« accrochée », une boucle de régulation tient en plus la fréquence encore plus
précisément, comme un régulateur de vitesse qui compense seul les petites
côtes.

La recherche ne couvre que ±600 kHz. Si votre LNB a un oscillateur autre que
9750 MHz, saisissez-le dans *Paramètres > Radio*.

### 8.2 Texte de balise

La balise centrale émet des lignes de texte en PSK. La fenêtre les affiche
bloc par bloc avec l'heure, lues sans codage ou avec correction d'erreurs.
Sans balise accrochée, il n'y a pas de texte.

### 8.3 Section Balise MM

La balise multimédia d'AMSAT-DL émet juste sous la balise CW supérieure. Elle
transporte le DX-cluster, les spectres des deux transpondeurs et des bulletins
AMSAT. StyXmtr la lit toujours en parallèle tant que le Pluto est sur QO-100,
où que se trouve le VFO.

La section indique la réception (*reçoit*, *trop faible*, *recherche*), la
qualité de réception dans le temps et les fichiers en cours d'arrivée. La
qualité s'appelle MER. Imaginez une cible : plus les points reçus sont serrés
autour du centre, plus la valeur est élevée. En dessous d'environ 11 dB,
seule une partie des trames passe. Un fichier n'est complet que lorsque tous
ses morceaux sont là. Ceux qui manquent arrivent au passage suivant.

**DX spots** ouvre une fenêtre avec les annonces de la balise, la plus
récente en haut. Les annonces apparaissent aussi au-dessus de la cascade.
**History** montre tous les fichiers stockés, y compris ceux des sessions
précédentes, et *Show* en ouvre un seul. StyXmtr range les fichiers
terminés dans le dossier `mmbeacon` du dossier de données.


## 9. Travailler avec d'autres programmes

### 9.1 WSJT-X et FreeDV

Pour que WSJT-X ou FreeDV puissent piloter StyXmtr, StyXmtr parle le
protocole du `rigctld` de Hamlib. C'est une sorte de langue commune que
comprennent presque tous les programmes radio. Activez la sortie dans
*Paramètres > Interfaces*, ou lancez avec `--rigctld`. Dans WSJT-X, réglez
ensuite :

* Rig : *Hamlib NET rigctl*, adresse `127.0.0.1:4532`
* PTT : *CAT*
* Mode : *Data/Pkt*
* Split : *None*

Le son passe par un câble virtuel (par exemple VB-Cable). C'est une carte son
qui n'existe que dans l'ordinateur : ce qu'un programme y joue, l'autre
l'entend. *Paramètres > Audio* propose pour cela une voie de données
séparée : *Sortie vers le programme de données* et *Entrée depuis le
programme de données*. Dès que vous choisissez USB-D ou LSB-D, StyXmtr
utilise ces câbles au lieu du haut-parleur et du microphone, et rebascule
quand vous changez de nouveau de mode. Choisissez les mêmes câbles dans
WSJT-X.

Si vous n'avez pas besoin de câble, par exemple parce que WSJT-X reçoit le son
par TCI ou que vous utilisez HamDRM, choisissez **aucun câble**. StyXmtr n'ouvre
alors aucune carte son. Recording, HamDRM, l'ALT-Modem et TCI reçoivent toujours
le son. Si l'entrée est sur *aucun câble*, la touche PTT reste verrouillée, car
aucun son n'arriverait. Par TCI, HamDRM et l'ALT-Modem, vous pouvez toujours
émettre. Les données CW offrent le même choix (paragraphe 9.6).

Le son passe sans modification : sans +20 dB, égaliseur, gain, Mic Mute,
AF, AF Mute, VOX, compresseur ni passe-haut. Les autres réglages du Jeu AF 1
et du Jeu AF 2 n'agissent pas non plus ici. Un niveau fixe s'applique à la
place : sous la sortie et sous l'entrée se trouve un champ **Niveau** en dB,
de −30 à +12 dB, 0 dB par défaut. Le niveau pour WSJT-X se règle donc là, et
non avec le volume.

Pour que cela se voie tout de suite, ces touches et réglages sont estompés et
verrouillés dans les modes de données, tout comme le Voice-Keyer. Leurs valeurs
sont conservées et s'appliquent de nouveau dès que vous choisissez par exemple
USB. PWR, l'ALC et la minuterie PTT agissent toujours. Le paragraphe 9.8 montre
tout le trajet du signal en réception et en émission.

Sur QO-100, le son reçu arrive en USB-D et LSB-D 0,15 s plus tard qu'en USB et
LSB. StyXmtr attend ce temps jusqu'à disposer de la correction de balise pour ce
moment précis. Le tremblement du LNB disparaît ainsi presque entièrement, et
HamDRM passe avec moins de S/N. Dans WSJT-X, la valeur *DT* augmente d'environ
0,15 s, ce qui ne gêne pas le décodage.

Quand vous passez en USB-D ou LSB-D, StyXmtr coupe RIT, XIT et le squelch
(SQL). Vous pouvez ensuite rallumer RIT et XIT si vous en avez besoin.

Si la voie de données reste sur « comme le haut-parleur » et
« comme le microphone », les données passent aussi par le haut-parleur et le
microphone.

WSJT-X déclenche l'émission par la même voie que le PTT. Avec `--no-tx`, il ne
peut donc pas émettre non plus.

**Sans câble virtuel : TCI.** WSJT-X à partir de la version 3 et quelques autres
programmes parlent aussi TCI. La commande, le son de réception et le son
d'émission passent par une seule connexion, vous n'avez donc pas besoin de câble
virtuel. Activez le **Serveur TCI** dans *Paramètres > Interfaces* ou démarrez
avec `--tci`. Dans WSJT-X, réglez :

* Rig : *TCI Client RX1*, adresse `127.0.0.1:50001`
* PTT : *CAT*
* Mode : *Data/Pkt*
* Split : *None*
* activez *Use TCI Audio*, puis redémarrez WSJT-X

Le port se change à côté de l'interrupteur si un autre programme l'utilise déjà.
Le volume, AF Mute et les niveaux sous *Audio* n'agissent pas sur le son par
TCI. Tant qu'un programme émet par TCI, le microphone et l'entrée de données se
taisent. La puissance se règle comme d'habitude avec PWR ou avec le curseur
*Pwr* de WSJT-X.

Le son par TCI a deux niveaux à lui, sous le port : **Niveau RX** pour le son
vers le programme et **Niveau TX** pour le son venant du programme. Les deux
vont de −30 à +12 dB et valent 0 dB par défaut. Ils agissent aussitôt et dans
tous les modes. Le niveau RX sert à régler l'indicateur de niveau de WSJT-X. Un
niveau TX plus bas réduit aussi la puissance. StyXmtr limite tout ce qui dépasse
la pleine échelle. Un signal limité est déformé, s'élargit et gêne les voisins.
Ne dépassez donc 0 dB en TX que si le programme fournit trop peu de niveau.
L'indication à côté des champs prend alors la couleur d'avertissement.

StyXmtr repasse en réception quand le programme perd la connexion, quand il ne
fournit plus de son pendant trois secondes ou quand vous appuyez sur le bouton
PTT. Le serveur n'est accessible que depuis le même ordinateur. Il ne transporte
ni spots, ni CW. Pour que le son arrive, StyXmtr doit pouvoir ouvrir lui-même un
haut-parleur ou une sortie.

**Commandes et mesures par TCI.** Un programme peut aussi régler par TCI la
largeur du filtre, le volume, AF Mute, le NR, l'Auto Notch, le squelch et la HW AGC,
et activer TX-Tune. Il reçoit en retour le S-mètre, la puissance et la fréquence
d'émission. Quelques valeurs diffèrent de ce que vous attendez peut-être :

* 0 dB de volume dans le programme correspond à 100 % sur le curseur *AF*. Seul
  StyXmtr lui-même peut aller plus fort.
* Avec un filtre SSB, le programme ne déplace que le bord extérieur ; le bord
  intérieur reste celui du filtre choisi.
* `AGC_GAIN` est dans StyXmtr le **Gain HF** de 0 à 70 dB. Il n'agit qu'avec *HW AGC
  Off*. Quand la HW AGC est active, le Pluto règle lui-même le gain et StyXmtr
  n'indique aucune valeur au programme.
* Le S-mètre est donné en dBm, S9 vaut −93 dBm. Sur QO-100, la balise compte comme
  S9 : la valeur y est donc une comparaison avec la balise.
* La puissance est celle à la sortie du Pluto, avant votre amplificateur, et
  indique la crête. StyXmtr ne mesure pas le ROS et indique donc 0.
* Sur QO-100, StyXmtr indique la fréquence d'émission comme dans le VFO, donc
  celle du downlink.

Quand un programme active TX-Tune, StyXmtr émet le signal de Tune choisi. Si la
connexion est coupée, TX-Tune s'arrête aussitôt.

**Split par TCI.** Un programme voit les deux VFO, peut accorder l'un et l'autre
et activer ou désactiver le split. Pour le programme, le canal 0 est toujours le
VFO que vous entendez et le canal 1 l'autre, même quand vous recevez sur le VFO B.
Dans WSJT-X, *Split : Rig* fonctionne donc aussi ; *None* marche comme avant.

Pendant l'émission en split, la fréquence d'émission ne bouge pas, même si un
programme veut la changer. Si un programme a activé le split et se déconnecte,
StyXmtr le désactive. Le split que vous avez activé vous-même reste actif.
Certains programmes le désactivent toutefois en se connectant, WSJT-X par exemple.
Vous n'entendez pas pour autant les deux VFO en même temps. Si le service du pont
est plus ancien, les programmes ne peuvent pas activer le split.

**Données I/Q par TCI.** Les skimmers et les programmes de panorama n'ont pas
besoin du son, mais d'une portion entière de la bande. Ils la reçoivent sous
forme de flux I/Q par le même port, et il n'y a rien d'autre à activer dans
StyXmtr. La largeur de la portion se règle dans le programme : 48, 96, 192 ou
384 kHz. Le transpondeur à bande étroite fait 500 kHz de large : même avec
384 kHz, vous n'en voyez donc qu'une partie.

Au départ, la portion est centrée sur la fréquence de réception. Si vous tournez
ensuite le VFO, elle reste en place. Elle ne suit que lorsque vous vous éloignez
du centre de plus de 40 % de la largeur réglée, soit environ 77 kHz avec 192 kHz.
Si plusieurs programmes tournent, c'est celui qui a la portion la plus étroite
qui compte. La correction d'après la balise vaut aussi pour les données I/Q. Le
volume, les filtres, la réduction de bruit et les niveaux pour TCI n'agissent
pas sur elles.

Si StyXmtr travaille par le réseau, les données I/Q viennent du service. Avec
384 kHz, cela fait un peu plus de 12 Mbit/s supplémentaires ; en WLAN, choisissez
plutôt une largeur plus petite. Le service doit pour cela être aussi récent que
le programme, un service plus ancien ne fournit pas d'I/Q.

### 9.2 LogRunner sur le même Pluto

Dans *Paramètres > Interfaces*, activez **Partager le poste avec LogRunner**.
StyXmtr ouvre alors son port 52100. Dans le contrôle TRX de LogRunner,
choisissez le Pluto, « PlutoTRX tourne » sur le réseau, l'adresse
`127.0.0.1:52100` et la clé que StyXmtr affiche à côté.

Les deux voient alors la même cascade et entendent la même réception. Le PTT
appartient à celui qui a émis en dernier. Celui qui relâche ou coupe la
connexion ne prend rien à l'autre. Si LogRunner s'en va, StyXmtr continue de
tourner.


### 9.3 Surfaces de contrôle et programmes personnels

La même sortie rigctld atteint presque tout ce que StyXmtr propose comme
curseur, choix ou bouton. Elle est prévue pour des surfaces de contrôle comme
la Logitech MX Creative Console ou un Loupedeck, mais aussi pour vos propres
scripts.

Quand Hamlib connaît un nom, StyXmtr reprend ce nom avec les unités de
Hamlib. `L AF 0.5` place le volume au milieu du curseur, soit 100 %.
`U ANF 1` active l'auto-notch. Les autres programmes qui parlent Hamlib en
profitent aussi. Ce que Hamlib ne connaît pas porte un nom propre et utilise
les unités de la fenêtre : `L FILTER_WIDTH 1800` règle la largeur du filtre
sur 1800 Hz, `L SCOPE_SPAN s25` l'étendue sur ±25 kHz et `L SCOPE_ZOOM 4x` le zoom en
mode FIX sur quatre fois.

Les commandes principales :

* `L`/`l` pour les niveaux et les choix, `U`/`u` pour les interrupteurs.
  `l ?` et `U ?` listent les noms.
* `J`/`j` et `Z`/`z` pour le décalage RIT et XIT, `N`/`n` pour le pas
  d'accord.
* `V VFOA` ou `V VFOB`, `S 1` pour le split, `G` pour A = B, A ⇄ B, le
  changement de bande et un pas vers le haut ou le bas.
* `E 3` puis `G TO_VFO` rappelle la touche mémoire 3, `G MEM_STORE` y
  enregistre fréquence et mode. `\get_memories` indique quelles touches sont
  occupées.
* `\send_voice_mem 2` joue M2 du voice keyer, `\stop_voice_mem` l'arrête,
  `\rec_voice_mem 2` enregistre.
* `\set_ptt_lease 1000` active un homme mort pour cette connexion : celui qui
  a passé en émission doit se signaler avec `\ptt_alive`, sinon StyXmtr
  relâche après une seconde. Une touche PTT ne peut donc pas rester bloquée.
* `\dump_controls` renvoie la liste complète avec les plages de valeurs. Une
  surface de contrôle peut en tirer ses touches.

Tous les noms, unités et plages se trouvent dans `docs/RIGCTLD.md`.

L'émission reste soumise au même verrou que le PTT. Avec `--no-tx`, StyXmtr
refuse aussi la puissance, le TX tune et la lecture du voice keyer.
Contrairement au PTT, le TX tune et le voice keyer continuent quand la
connexion se termine. Un script peut ainsi lancer une mémoire et se
déconnecter aussitôt. Le TX tune s'arrête au plus tard après 90 secondes, le
voice keyer à la fin de l'enregistrement. Avec *Répéter*, il continue jusqu'à
ce que vous l'arrêtiez.


### 9.4 Contrôleurs MIDI

Un contrôleur MIDI avec encodeurs, touches et faders pilote StyXmtr aussi
bien que la souris, et il n'a pas besoin d'être cher. StyXmtr accepte
n'importe quel contrôleur. Vous lui montrez une fois quel réglage doit faire
quoi, et il s'en souvient. Pour deux appareils répandus, une affectation
toute prête est fournie.

Dans *Paramètres > MIDI*, choisissez d'abord l'**Entrée**. Si l'appareil est
branché, StyXmtr l'ouvre aussitôt. Si vous le branchez plus tard, StyXmtr le
remarque en une demi-seconde au plus. À côté, **Dernier** affiche le dernier
message de l'appareil, par exemple « CC 1, canal 1, valeur 65 ». Vous voyez
ainsi tout de suite si le contrôleur envoie quelque chose, et quoi.

![Paramètres, page MIDI.](images/fr/settings_midi.png)

**Apprendre.** Sous *Nouvelle affectation*, choisissez une fonction, appuyez
sur *Apprendre*, puis bougez le réglage ou appuyez sur la touche. Tournez un
encodeur de quelques crans vers la droite. C'est ainsi que StyXmtr découvre
comment il compte. Pendant l'apprentissage, rien ne part vers le Pluto, pas
même d'une touche PTT. Si le réglage était déjà affecté, il passe à la
nouvelle fonction.

En dessous figurent toutes les affectations avec leur **type** : *Touche*,
*Réglage (absolu)* ou encodeur. Les fabricants comptent un cran d'encodeur de
trois façons. La liste les nomme d'après les valeurs d'un cran vers la
droite et vers la gauche : *Encodeur 1/127*, *Encodeur 65/63* et
*Encodeur 1/65*. Le premier et le troisième se ressemblent quand on tourne à
droite. Si un encodeur part dans le mauvais sens vers la gauche, changez le
type ici. *Retirer* supprime une affectation. Tout s'applique aussitôt et
reste après un redémarrage.

**Ce que font les fonctions.** La plupart correspondent à un curseur, un
choix ou un bouton de la fenêtre. Un encodeur change un niveau pas à pas, un
fader sur toute la plage, et une touche sur un choix passe au suivant.
Certaines se comportent comme sur le dialpad de la console Logitech :

* **VFO-DYN** accorde de 1 Hz par cran quand vous tournez lentement, et de
  10 Hz, 100 Hz ou 1 kHz quand vous tournez plus vite. Revenez en arrière ou
  marquez une courte pause, et c'est de nouveau 1 Hz. Le soulignement de
  l'affichage de fréquence reste sur 1 Hz.
* **VFO (pas propre)** accorde d'un pas par cran. Vous choisissez le pas avec
  *VFO STEP UP* et *VFO STEP DOWN* ou avec les touches *Pas 1 Hz* à
  *Pas 100 MHz*.
* Un **réglage absolu sur le VFO** fonctionne aussi, pour les appareils sans
  encodeurs. Chaque changement compte alors comme un cran. Il bute toutefois
  à ses extrémités.
* Maintenues, ces touches **se répètent** : *Pas en haut* et *Pas en bas*
  toutes les 0,1 s, le volume par pas de 5 % toutes les 0,15 s, *Mémoire
  suivante* et *précédente* et *VFO STEP* toutes les 0,4 s, *Bande suivante*
  et *précédente* toutes les 0,5 s.
* **Jeu AF 1** et **Jeu AF 2** basculent haut-parleur et microphone (paragraphe
  4.1). La touche du jeu actif s'allume si l'appareil a des LED.
* **Mémoire 1 à 10** : un appui court rappelle la mémoire. Maintenez une
  demi-seconde et StyXmtr y enregistre fréquence, mode, filtre, NR et SQL.
* **Voice keyer M1 à M8** : un appui court joue la mémoire. Maintenez une
  demi-seconde et l'enregistrement commence. L'appui suivant sur la même
  touche l'arrête.
* **MR1 à MR8 marche/arrêt** : un appui court commute le récepteur Memory. Maintenez
  une demi-seconde et il enregistre le VFO, comme dans la fenêtre. **MR1 à MR8 son
  marche/arrêt** garde son audio dans le haut-parleur ; l'appui suivant le libère.
  Cela ne marche que tant que le récepteur est allumé. *MR1 > VFO*
  fonctionne comme le bouton MR > VFO de la fenêtre (section 6.4).
* **Roger beep**, **CW ID** et **QTOC-Decode** s'allument et s'éteignent. *Émettre
  QTOC* lance la mesure ou l'interrompt, *QTOC Apply* reprend la valeur.
* **PTT (maintenir)** n'émet que tant que la touche est enfoncée, au plus ce que permet la minuterie PTT d'affilée (5 minutes en usine, section 10). Si
  quelqu'un tire le câble, StyXmtr relâche aussitôt le PTT. Avec `--no-tx`,
  StyXmtr n'émet pas non plus par MIDI.
* **PTT (verrouillé)** passe en émission au premier appui et revient en
  réception au second, comme le bouton PTT de StyXmtr. Si StyXmtr émet déjà,
  par exemple depuis ce bouton, un appui revient en réception. La minuterie PTT s'applique ici aussi. Si elle vaut 0, StyXmtr émet sans limite de durée. Si
  quelqu'un tire le câble, StyXmtr revient aussitôt en réception.

**LED et anneaux de LED.** Choisissez encore une fois l'appareil sous
**Sortie**, et le contrôleur montre ce qui s'applique. Les touches
s'allument pour les commutateurs actifs, le mode en cours, VFO A ou B, la
mémoire utilisée, le pas choisi et la balise automatique. Voice keyer, tune
et PTT s'allument pendant l'émission ou l'enregistrement. Les anneaux de LED
et les faders motorisés suivent le niveau, même quand vous le changez à la
souris. Un réglage que vous tournez est laissé tranquille un tiers de
seconde. Par défaut, StyXmtr allume une LED avec la valeur 127. Si un
appareil veut une autre valeur, son modèle l'indique. StyXmtr ne gère pas
les couleurs.

**Modèles.** Sous **Modèle**, choisissez une affectation toute prête et
appuyez sur *Appliquer*. Elle remplace toute l'affectation précédente.
Ensuite, vous la modifiez comme d'habitude. Si rien n'est encore affecté,
StyXmtr choisit lui-même le modèle qui convient quand vous branchez
l'appareil, d'après son nom.

Deux modèles sont fournis. Nous les avons tirés des réglages d'usine des
fabricants et ne les avons encore essayés sur aucun appareil réel. C'est
pourquoi leur nom se termine par « (ungeprüft) », « non vérifié » en
allemand.

* **Behringer X-Touch Mini** : en mode standard sur le canal 11. Ses
  encodeurs envoient des valeurs absolues d'usine. Pour accorder, passez-les
  en relatif dans le X-Touch Editor, puis changez le type dans StyXmtr.
* **Korg nanoKONTROL2** : en mode CC sur le canal 1. Les LED ne suivent
  StyXmtr que lorsque le mode LED est réglé sur *External* dans le Korg
  Kontrol Editor.

Votre propre affectation se garde comme modèle : saisissez un nom, appuyez
sur *Enregistrer*. Elle devient un fichier JSON dans le dossier `MIDI` à côté
de `StyXmtr.ini`, c'est-à-dire `~/StyXmtr/MIDI`. De là, vous pouvez la
partager. Si votre modèle porte le nom d'un modèle fourni, le vôtre
s'applique. Le format du fichier est décrit dans `docs/RIGCTLD.md`.

Sans contrôleur, vous pouvez essayer avec un câble MIDI virtuel, comme
loopMIDI sous Windows ou le bus IAC sur Mac, et un clavier à l'écran comme
VMPK.


### 9.5 Logitech MX Creative Console

Le keypad et le dialpad de la Logitech MX Creative Console pilotent StyXmtr de
deux façons. C'est vous qui choisissez :

* **Directement dans StyXmtr**, sans logiciel Logitech. Cela fonctionne sur le
  Raspberry Pi, sous Windows et sous macOS. Les affectations se font dans
  la page *Console* des paramètres (section 9.5.1).
* **Par Logi Options+ et le plugin StyXmtr**, sous Windows et macOS
  (section 9.5.2). C'est la voie pour le Loupedeck CT et Live.

Les deux à la fois, cela ne marche pas. Chaque rotation du bouton arriverait
deux fois, une fois par le plugin et une fois par StyXmtr.

#### 9.5.1 Directement dans StyXmtr

Le keypad se branche par son câble USB. Appairez le dialpad une fois dans les
réglages Bluetooth du système ; ensuite StyXmtr le trouve tout seul. Sur le
Pi, le script d'installation met en place les droits nécessaires
(section 2.3).

Dans *Paramètres > Console*, cochez **Piloter la MX Creative Console
directement, sans Logi Options+**. Sur le Pi, la case est cochée d'origine,
sous Windows et macOS non. En dessous, vous voyez si le keypad et le dialpad
sont connectés et ce que vous avez pressé ou tourné en dernier.

![Paramètres, page Console.](images/fr/settings_console.png)

L'image montre les deux appareils vus de dessus, tels qu'ils sont posés devant
vous. Les neuf touches d'affichage portent les mêmes images que sur le keypad.
Pour affecter :

1. Cliquez dans l'image sur une touche, le grand bouton, la molette ou l'une
   des quatre touches du dialpad. Ou appuyez ou tournez sur l'appareil :
   l'élément s'allume un instant en jaune dans l'image et il est choisi. En
   dessous, vous lisez de quel élément il s'agit et ce qu'il fait en ce
   moment.
2. Choisissez la fonction. Le menu est classé par groupes comme *VFO*,
   *Réception*, *Émission* ou *Mode*. Chaque groupe s'ouvre vers la droite.
   Pour le bouton et la molette, il ne propose que des fonctions de rotation,
   pour les touches que des fonctions de touche.
3. Appuyez sur **Affecter**. Ou appuyez sur **Apprendre**, puis sur
   l'appareil sur la touche ou le bouton qui doit recevoir la fonction. Si
   l'élément ne convient pas à la fonction, StyXmtr le dit et continue
   d'attendre.

« – libre – » vide de nouveau un élément.

**Pages** : les touches d'affichage ont jusqu'à huit pages. Les deux petites
touches en bas à gauche du keypad changent de page, tout comme les flèches de
l'image et la liste **Page**. La dernière page de la liste est toujours vide :
ce que vous y affectez devient une nouvelle page. Le dialpad reste le même sur
toutes les pages.

**Modèles** : *StyXmtr par défaut* est prêt d'origine. Le grand bouton accorde
avec VFO-DYN, la molette avec son propre pas. Les touches d'affichage portent
mémoires, NR, A/B, bandes et volume ; la page 2 porte Mode, Filtre, HW AGC et les
pas fixes. Enregistrez votre propre affectation sous un nom ; elle va dans le
dossier `StyXmtr/Console`, à côté de `StyXmtr.ini`. **Appliquer** remplace
toute l'affectation par le modèle choisi.

Les touches se comportent comme avec le plugin (section 9.5.2) :

* **Mémoire** : un appui court rappelle, un appui d'une demi-seconde y
  enregistre fréquence, mode, filtre, NR et SQL.
* **Manipulateur vocal M1 à M8** : un appui court lit, un appui long
  enregistre.
* **RIT et XIT** : un appui court commute, un appui long remet le décalage à 0.
* **MR1 à MR8** : la touche *marche/arrêt* affiche la fréquence et s'allume tant que
  le récepteur Memory est en marche. Un appui d'une demi-seconde enregistre le VFO.
  La touche *son marche/arrêt* affiche ON ou OFF.
* **PTT (maintenu)** émet tant que la touche est enfoncée. **PTT (verrouillé)**
  émet au premier appui et repasse en réception au second. Les deux reviennent en réception au plus tard avec la minuterie PTT (section 10).
* Les interrupteurs s'allument en orange tant qu'ils sont actifs, l'émission
  et le Tune en rouge.

**VFO-DYN** sur le grand bouton accorde par pas de 1 Hz à 1 kHz selon la
vitesse de rotation, comme dans le plugin : lentement 1, 2, 5 ou 10 Hz, plus
vite 25, 50 et 250 Hz, en tournant vite 500 Hz et 1 kHz. Relâchez, et le pas
redescend palier par palier jusqu'à 1 Hz. Tournez en sens inverse, et 1 Hz
s'applique aussitôt.

**Logi Options+ sur le même ordinateur** : tant qu'Options+ tourne, StyXmtr
laisse la console tranquille et affiche un avis sur la page. Options+
continue de tourner en arrière-plan, même fenêtre fermée. Vous avez alors deux
possibilités :

* **Arrêter Options+** : le bouton de l'avis arrête les services d'Options+,
  et StyXmtr prend aussitôt le relais. Le plugin StyXmtr dans Options+ s'arrête
  du même coup. Après un redémarrage de l'ordinateur, Options+ tourne de
  nouveau et StyXmtr lui rend la console.
* **Rester avec Options+** : décochez la case et travaillez avec le plugin
  comme en section 9.5.2.

#### 9.5.2 Par Logi Options+ et le plugin

Avec un plugin, vous pilotez StyXmtr depuis le keypad et le dialpad de la
Logitech MX Creative Console, ainsi que depuis un Loupedeck CT ou Live. Cela
fonctionne sous Windows et macOS. Pas sur le Raspberry Pi, car Logitech n'y
propose pas son logiciel. Laissez pour cela décochée la case de
*Paramètres > Console*.

Il vous faut trois choses :

1. **Logi Options+** de Logitech. Vous configurez la console avec de toute
   façon, et il apporte le Logi Plugin Service, qui charge les plugins.
2. **Le plugin** `StyXmtr_<version>.lplug4` de la publication de StyXmtr. Un
   double-clic sur le fichier le transmet à Logi Options+, qui l'installe
   après confirmation. Un plugin plus récent s'installe de la même façon, par
   dessus l'ancien.
3. **La sortie rigctld** de StyXmtr, dans *Paramètres > Interfaces*. C'est par
   elle que le plugin parle à StyXmtr, sur le même ordinateur, à
   `127.0.0.1:4532`.

Dans Logi Options+, choisissez la console, puis le plugin StyXmtr. Les
actions sont en anglais et regroupées, par exemple *VFO*, *Receive*,
*Transmit*, *Audio*, *Scope*, *Memory* et *Voice keyer*. Glissez-les sur les
touches et les molettes. Si StyXmtr ne tourne pas ou si la sortie est
coupée, les touches restent grises et les molettes affichent « offline ».

**Sur une molette** vont *VFO*, *VFO-DYN*, les niveaux comme *Volume*,
*Squelch* ou *Power* et les choix comme *Mode*, *Band* ou *Filter*. *VFO* et
*VFO-DYN* se comportent comme décrit à la section 9.4 : *VFO* avec son propre
pas, un appui sur la molette change le pas, *VFO-DYN* de 1 Hz à 1 kHz selon
la vitesse de rotation. Sur un niveau, un appui bascule le commutateur
correspondant, par exemple *Volume* la coupure du son et *NR level* la
réduction de bruit.

**Sur une touche** vont :

* les commutateurs, par exemple *NR (switch)* ou *Split (switch)*. Ils
  s'allument en orange tant qu'ils sont actifs, *TX tune* en rouge.
* les choix marqués *(next)*, par exemple *Mode (next)*. Chaque appui prend
  la valeur suivante, et la touche l'affiche.
* des boutons comme *VFO A*, *A = B*, *Band up*, *USB*, *VFO STEP UP* ou
  *Beacon auto*. Le mode en cours, le VFO et le pas choisi s'allument.
* **Memory 1 à 10** : une touche occupée affiche « M1 » et la fréquence en
  dessous, comme au-dessus de la cascade. Un appui court rappelle, maintenir
  une demi-seconde y enregistre fréquence et mode.
* **Voice keyer M1 à M8** : un appui court joue, maintenir une demi-seconde
  lance l'enregistrement, l'appui suivant l'arrête. Rouge pendant l'émission
  ou l'enregistrement.
* *AF-Set 1* et *AF-Set 2* dans le groupe *Audio* basculent haut-parleur et
  microphone et s'allument en orange tant que leur jeu s'applique. Ils demandent
  le plugin 0.49.
* *AF UP* et *AF DOWN* pour le volume par pas de 5 %, *TX Tune sine*,
  *two-tone* et *pulse* pour le tune avec un signal fixe (un nouvel appui
  l'arrête).
* **PTT (hold, key)** : n'émet que tant que la touche est enfoncée. Si le
  relâchement se perd, StyXmtr relâche lui-même le PTT après une seconde sans
  signe de vie, de même si la liaison se coupe, et au plus tard après 120
  secondes. Cette limite vient du plugin lui-même. Si la minuterie PTT de la section 10 est plus courte, c'est elle qui s'applique.
* **PTT (latch, key)** : le premier appui émet, le second reçoit. Si StyXmtr
  émet déjà, un appui revient en réception. Au lieu des 120 secondes, c'est la minuterie PTT qui s'applique (section 10). Si le
  plugin ou Options+ disparaît, StyXmtr revient en réception après une seconde
  sans signe de vie. Il faut le plugin 0.32 ou plus récent.

Les touches maintenues se répètent comme sur un contrôleur MIDI : pas en haut
et en bas, volume, mémoire suivante et précédente, taille du pas et bande.

### 9.6 Programmes CW et décodeurs CW

Si vous manipulez depuis un programme à part, comme MorseKeyer, ou si un
décodeur doit lire en même temps, prenez les modes **CW-D** et **CW-R-D**. Ils
se trouvent dans la liste **Mode** à côté de CW et CW-R.

La réception se fait comme en CW et CW-R : CW-D écoute sur la bande latérale
supérieure, CW-R-D sur l'inférieure. Le son arrive au programme sans
traitement, comme en USB-D, donc sans réduction de bruit, égaliseur ni AF Mute. Ici aussi, un
niveau fixe remplace le volume, avec ses propres champs **Niveau** sous la
sortie et l'entrée dans la partie *Données CW*, 0 dB par défaut. Les réglages
des jeux AF n'agissent pas. Quand vous passez en CW-D ou CW-R-D, StyXmtr
coupe RIT, XIT et SQL. Vous pouvez ensuite rallumer RIT et XIT. Le
paragraphe 9.8 explique ce qui change encore.

StyXmtr émet le son que livre le programme et décale la fréquence d'émission
de la tonalité CW. Si le programme produit son son à la même tonalité que
StyXmtr, la porteuse tombe exactement sur la fréquence affichée. Cela passe
par la voie d'émission normale, la CW fonctionne donc aussi sur QO-100. Vous
commandez le PTT comme en USB-D, avec le bouton PTT ou par rigctld
(paragraphe 9.3). Le VOX ne déclenche pas dans ces modes.

Les cartes son se choisissent sous *Paramètres > Audio*, dans la partie
*Données CW* : *Sortie vers le programme CW* et *Entrée depuis le programme
CW*. Elles sont séparées de la voie de données pour USB-D et LSB-D, ainsi
WSJT-X et le programme CW ont chacun leur propre câble virtuel. Si les champs
restent sur « comme le haut-parleur » et « comme le microphone », CW-D passe
par le haut-parleur et le microphone.

Par rigctld, StyXmtr annonce CW-D comme `CW` et CW-R-D comme `CWR`. Si un
programme passe en `CW` par rigctld, StyXmtr se retrouve en CW normale.

Pour simplement lire, vous n'avez pas besoin d'un programme à part : StyXmtr a un
décodeur CW intégré, voir le paragraphe 5.9.

### 9.7 Carnet de trafic avec Log4OM

StyXmtr ne tient pas de carnet de trafic. C'est le rôle d'un logiciel de log
comme Log4OM 2. Il lit la fréquence et le mode par la même sortie rigctld que
WSJT-X. Chaque QSO que vous saisissez dans Log4OM reçoit alors la fréquence,
la bande et le mode de StyXmtr, sans rien taper.

Dans StyXmtr, activez la sortie rigctld dans *Paramètres > Interfaces*
(section 9.1). Dans Log4OM, procédez ainsi :

1. Ouvrez *Settings > Program configuration > CAT Interface*.
2. Choisissez **Hamlib** comme interface et cochez **Auto start CAT**.
3. Enregistrez avec *Save and apply*.
4. Ouvrez *Connect > CAT > Show CAT interface*. Choisissez **NET rigctl**
   comme poste, saisissez `127.0.0.1:4532` comme adresse et connectez.

Quand le voyant CAT vert s'allume en bas de Log4OM et que la fréquence de
StyXmtr s'affiche en haut, la liaison fonctionne. Tournez le VFO dans StyXmtr,
Log4OM suit.

Log4OM et WSJT-X peuvent utiliser la sortie rigctld en même temps. StyXmtr
sert chaque programme par sa propre connexion.

Deux choses sont bonnes à savoir. La sortie n'écoute que sur cet ordinateur :
Log4OM doit donc tourner sur le même PC que StyXmtr. Et Log4OM peut lancer son
propre rigctld pour Hamlib. S'il occupe déjà le port 4532, StyXmtr signale le
port comme occupé, ou Log4OM ne trouve aucun poste. Lancez alors StyXmtr avec
`--rigctld-port 4533` et saisissez `127.0.0.1:4533` dans Log4OM.


### 9.8 Ce qui change en USB-D, LSB-D, CW-D et CW-R-D

En USB, LSB et CW, StyXmtr prépare le son pour votre oreille et votre voix. Un
décodeur a besoin du contraire. Il exploite justement les détails fins qu'une
réduction de bruit ou un compresseur modifie. Dans les quatre modes avec le
**D**, StyXmtr écarte donc tout ce qui ne sert qu'à la parole. La bande latérale
et la fréquence sont les mêmes qu'en USB, LSB, CW et CW-R.

#### Réception : du Pluto au programme

| Étape | USB, LSB, CW, CW-R | USB-D, LSB-D | CW-D, CW-R-D |
|---|---|---|---|
| HW AGC du Pluto | selon le réglage | coupé au changement | coupé au changement |
| Filtre | selon le réglage | FIL 0 au changement, de 100 à 3600 Hz | FIL 0 au changement, 500 Hz autour de la tonalité CW |
| Correction de balise sur QO-100 | immédiate | alignée dans le temps, le son arrive 0,15 s plus tard | immédiate |
| Auto notch | en USB et LSB | sans effet | sans effet |
| DSP AGC | selon le réglage, moyen avec Auto, temps propres en CW | Auto au changement, lent | Auto au changement, lent |
| NR | selon le réglage | sans effet | sans effet |
| Squelch | selon le réglage | coupé au changement | coupé au changement |
| Volume | réglage *AF* | niveau fixe *Données* | niveau fixe *Données CW* |
| AF Mute, RX Mute | agissent | sans effet | sans effet |

**HW AGC :** Avec *HW AGC Off*, c'est le **Gain HF** fixe de la section Réception qui
s'applique. Un signal fort quelque part dans la bande n'écrase donc pas toute la
réception. Derrière le filtre, la **DSP AGC** de StyXmtr continue pourtant
de fonctionner. Elle garde le son dans la plage que la carte son traite bien et,
après un signal fort, prend son temps avant de remonter. Elle rend tous les signaux
du filtre plus forts ou plus faibles en même temps, l'écart entre eux reste donc
le même. Si vous ne voulez aucune commande, passez à *DSP AGC Off* après le
changement (paragraphe 5.5).

**Filtre :** En USB-D et LSB-D, il est assez large pour que le programme voie
d'un coup toute la plage audio habituelle. En CW-D et CW-R-D, il reste étroit.
Avec la tonalité CW par défaut de 600 Hz, le programme entend de 350 à 850 Hz.

**Correction de balise :** Le paragraphe 9.1 explique pourquoi USB-D et LSB-D
attendent 0,15 s. En CW-D et CW-R-D, cette attente n'existe pas.

**RX Mute :** Sur QO-100, le programme reçoit le son même pendant que vous
émettez. Il entend donc votre propre signal via le satellite. Sur les bandes
directes, la réception est muette en émission, comme toujours.

Ce que StyXmtr règle au changement, vous pouvez ensuite le modifier à la main,
par exemple choisir un filtre plus étroit ou activer la HW AGC. Quand vous revenez,
vos valeurs précédentes de HW AGC, de DSP AGC, de filtre, de NR, d'Auto notch, de squelch et d'AF
s'appliquent de nouveau. StyXmtr ne retient pas ce que vous y avez changé dans le
mode de données. Si vous passez seulement d'un mode D à un autre, tout reste en
l'état.

**Par TCI**, les deux niveaux TCI du paragraphe 9.1 remplacent les champs
*Niveau*.

#### Émission : du programme au Pluto

| Étape | USB, LSB | USB-D, LSB-D, CW-D, CW-R-D |
|---|---|---|
| Source | microphone, Voice-Keyer, Recording | entrée depuis le programme |
| Mic NR, +20 dB, égaliseur, MIC, Mic Mute | selon le réglage | sans effet |
| VOX | selon le réglage | ne déclenche pas |
| Niveau | réglage *MIC* | niveau fixe sous l'entrée |
| High-pass, présence, compresseur, écrêtage | selon le réglage | coupés |
| Bande passante d'émission | *TBW* | toujours de 100 à 2800 Hz |
| ALC et limiteur | agissent | agissent |
| Roger beep, CW ID | selon le réglage | ne sont pas émis |
| PWR, minuterie PTT | agissent | agissent |

**Bande passante d'émission :** En USB-D et LSB-D, la réception va jusqu'à
3600 Hz, l'émission seulement jusqu'à 2800 Hz. Vous voyez donc aussi dans le
programme des signaux sur la fréquence audio desquels vous ne pouvez pas
répondre. Placez votre tonalité d'émission entre 200 et 2700 Hz environ. Si le
correspondant est plus haut, réajustez le VFO.

**L'ALC et le limiteur** protègent l'émetteur de la surmodulation. En données, ils
devraient avoir le moins possible à faire, car chaque intervention déforme le
signal, et un signal surmodulé s'élargit. Si l'instrument **ALC** bouge pendant
l'émission, le son est trop fort. Baissez alors le niveau dans le programme ou le
champ **Niveau** sous l'entrée. Même sans action de l'ALC, restez un peu en
dessous du niveau maximal. Pensez-y : un son plus faible réduit aussi la
puissance d'émission, car PWR vaut pour le plein niveau.

**Autres sons :** Tout ce qui arrive à l'entrée part sur l'air. Utilisez donc un
câble virtuel dédié, sinon les sons de Windows ou d'un navigateur se retrouvent
aussi sur la bande.

#### La fréquence d'émission en CW-D et CW-R-D

En USB-D et LSB-D, la fréquence affichée est la porteuse supprimée. Un son de
1500 Hz se trouve 1500 Hz au-dessus en USB-D et 1500 Hz en dessous en LSB-D.

En CW-D et CW-R-D, StyXmtr affiche au contraire la fréquence où se trouve votre
porteuse. Pour cela, il décale la réception et l'émission de la tonalité CW,
600 Hz par défaut. Si votre programme CW livre aussi 600 Hz, cela tombe juste.
Avec 700 Hz, vous êtes décalé de 100 Hz : au-dessus de la fréquence affichée en
CW-D, en dessous en CW-R-D.

Ici aussi, c'est le son qui est émis. En CW sur les bandes directes, StyXmtr
manipule lui-même une porteuse, avec des flancs doux et un maintien du PTT de
0,8 s. En CW-D et CW-R-D, la vitesse et les flancs viennent du programme, et
c'est vous ou le programme qui commandez le PTT.

#### Si le programme décode mal

* S'il indique trop ou trop peu de niveau, corrigez le champ **Niveau** sous la
  sortie. Le réglage *AF* n'agit pas ici.
* Restez-y si possible à 0 dB ou en dessous. Au-delà, un limiteur peut
  intervenir, et il mélange les signaux entre eux.
* Si vous avez resserré le filtre, il manque au programme les signaux en dehors.
  Choisissez de nouveau FIL 0.
* Vérifiez que la réduction de bruit et les effets sonores sont coupés aussi dans
  le programme et dans les réglages de son de l'ordinateur. StyXmtr n'a aucune
  influence dessus.

### 9.9 SSTV analogique avec QSSTV

Pour les images numériques, HamDRM est déjà intégré (section 7.8). Les images SSTV
analogiques s'envoient et se reçoivent avec un programme séparé, par exemple
QSSTV. Comme pour WSJT-X, la commande passe par la sortie rigctld et le son par
des câbles virtuels. Les noms ci-dessous sont ceux de QSSTV-Experimental 10.3.1.

Dans StyXmtr :

1. Activez la sortie rigctld dans *Paramètres > Interfaces*.
2. Dans *Paramètres > Audio*, choisissez un câble virtuel pour *Sortie vers le
   programme de données* et un autre pour *Entrée depuis le programme de
   données*. Prenez deux câbles séparés, un pour chaque sens.
3. Choisissez le mode **USB-D**, ou **LSB-D** dans les segments de bande en LSB.
   StyXmtr n'utilise ces câbles que dans les modes de données.

Dans QSSTV, ouvrez *Options > Configuration* :

1. À la page *CAT*, cochez **Enable Hamlib Cat Interface**.
2. Choisissez **Hamlib NET rigctl** comme *Radio Model*.
3. Dans *Serial Port/Host*, effacez ce qui s'y trouve et tapez `127.0.0.1:4532`,
   sans `http://`. Le champ ressemble à une liste déroulante, mais on peut y
   écrire. Le débit, la parité et le handshake n'ont pas d'importance ici.
4. Réglez *PTT Control via* sur **CAT (Data port)**.
5. Appuyez sur **Restart CAT Interface**.
6. À la page *Sound*, choisissez les mêmes câbles que dans StyXmtr. La sortie de
   StyXmtr est l'entrée de QSSTV et inversement.

Les entrées de la page *Frequencies* de QSSTV changent aussi le mode. Choisissez-y
`PKTUSB`, qui correspond à USB-D dans StyXmtr, et `PKTLSB` pour LSB-D. Avec `USB`,
StyXmtr quitte le mode de données et reprend le microphone.

#### Si QSSTV ne se connecte pas

* **Invalid parameter :** *Serial Port/Host* contient encore un port série, `COM1`
  par défaut sous Windows, ou l'adresse contient une barre oblique. Saisissez
  `127.0.0.1:4532`.
* **failed to connect :** la sortie rigctld est désactivée, ou StyXmtr utilise un
  autre port.
* QSSTV doit tourner sur le même ordinateur que StyXmtr. La sortie n'accepte
  aucune connexion venant d'autres ordinateurs.

### 9.10 Qui écoute où : le StyXmtr-Reporter

Sur QO-100, on n'entend que les stations qui émettent. Celles qui se contentent
d'écouter restent invisibles. Le StyXmtr-Reporter change cela : il montre quelle
station écoute sur quelle fréquence du transpondeur à bande étroite. Avant de
lancer un appel CQ, vous voyez donc s'il y a quelqu'un à proximité. Tout se
trouve dans *Paramètres > StyXmtr-Reporter*.

Signaler et consulter sont deux choses séparées. Vous pouvez utiliser la liste
et les repères sans signaler votre propre fréquence. À l'origine, les deux sont
désactivés.

#### Signaler sa propre fréquence

Saisissez d'abord votre indicatif dans *Radio*. Cochez ensuite **Signaler la
fréquence de réception**. La première fois, une note vous dit ce qui devient
public, et rien ne part avant que vous n'appuyiez sur **Activer**.

StyXmtr envoie un signalement peu après la connexion, puis toutes les
5 minutes. Si vous changez de fréquence ou de mode, un nouveau signalement
suit, au plus un par minute. Tant que vous tournez encore le VFO, StyXmtr
attend. Les écarts de moins de 100 Hz partent avec le prochain signalement
régulier. Seul le récepteur principal compte, pas les récepteurs Memory.

La ligne sous la case indique l'état, par exemple « Signalé à 14:05 UTC ». En
dehors de 10489,500 à 10490,000 MHz, avec le transpondeur simulé et pendant la
lecture I/Q, StyXmtr ne signale rien.

#### Ce que les autres voient de vous

Votre indicatif, votre fréquence de réception, le mode et l'heure du dernier
signalement sont publics. Chacun peut les lire, dans StyXmtr et dans le
navigateur à l'adresse <https://logrunner.dl1egl.de/StyXmtr-Reporter/>. Gardez à
l'esprit qu'un indicatif mène le plus souvent à un nom et à une adresse, et que
la liste révèle quand vous êtes à la station.

Si vous désactivez la fonction, déconnectez la radio, quittez le transpondeur à
bande étroite ou fermez StyXmtr, votre entrée disparaît aussitôt. Si internet
manque à ce moment-là, le serveur l'efface au plus tard 60 minutes après le
dernier signalement. Il n'y a pas d'historique : seul le dernier signalement de
chaque indicatif est conservé.

La politique de confidentialité (en anglais) donne les détails :
<https://logrunner.dl1egl.de/en/privacy-policy/>.

#### La liste

**Afficher la liste** ferme les paramètres et ouvre une fenêtre à part avec la
date, l'heure UTC, la fréquence en kHz, l'indicatif et le mode. En haut,
**Signalements des dernières** fixe jusqu'où remonte la liste, de 5 à
60 minutes. Un clic sur un en-tête trie, un second inverse l'ordre. Un
double-clic sur une ligne règle la fréquence et le mode, mais pas pendant
l'émission.

Tant que la fenêtre est ouverte, StyXmtr récupère la liste environ une fois par
minute. L'heure de la liste figure en bas.

#### Les indicatifs au-dessus de la cascade

Avec **Afficher les repères StyXmtr-Reporter**, les indicatifs apparaissent
aussi au-dessus de la cascade, exactement sur la fréquence où la station écoute.
La fenêtre n'a pas besoin d'être ouverte, il suffit que la radio soit connectée.
Un clic règle la fréquence et le mode ; il est bloqué pendant l'émission.

Si plusieurs stations écoutent sur la même fréquence, le nombre des autres suit
l'indicatif, par exemple « DL1EGL +3 ». Au survol de la souris, StyXmtr les
nomme avec la fréquence, le mode et l'âge du signalement. Vos mémoires, vos
repères de fréquence et les autres marques gardent leur place. Quand la place
manque, des stations se regroupent dans un même repère, ou le repère est omis.
La liste les montre toutes. Votre propre indicatif ne reçoit pas de repère.

Chacun saisit lui-même son indicatif, et personne ne le vérifie. De plus, une
entrée signifie seulement que le récepteur est réglé là. Le Reporter ne sait
pas si quelqu'un est assis devant l'appareil.

#### Le panneau d'état pour votre propre site web

Vous avez votre propre site web ? Vous pouvez y placer un petit panneau qui
montre si vous écoutez, et où. Avec un point vert, il affiche par exemple
« Listening on 10 489 666 USB » (à l'écoute sur cette fréquence), avec un point
gris « Not listening right now » (pas à l'écoute). Le panneau n'existe qu'en
anglais. Pour qu'il affiche quelque chose, **Signaler la fréquence de
réception** doit être activé.

Dans les lignes suivantes, mettez votre indicatif à la place de DL1EGL, sans
ajout comme /P. Ce panneau s'actualise de lui-même toutes les 30 secondes :

```html
<iframe src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL"
  width="340" height="64" style="border:0;border-radius:6px"></iframe>
```

Si votre site n'accepte pas d'iframe, utilisez l'image. Elle ne change que
lorsque le visiteur recharge la page :

```html
<a href="https://logrunner.dl1egl.de/StyXmtr-Reporter/"><img
  src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg"
  width="340" height="64" alt="StyXmtr-Reporter: DL1EGL"></a>
```

L'aspect clair ou sombre dépend de l'appareil du visiteur. Si votre site est
toujours sombre ou toujours clair, fixez l'aspect dans l'adresse. Ajoutez
`?theme=dark` (sombre) ou `?theme=light` (clair), juste après l'indicatif pour
l'iframe et après `.svg` pour l'image :

```text
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL?theme=dark
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg?theme=dark
```

Si vous désactivez le signalement, le panneau passe à « Not listening right
now » à son prochain chargement. Si les signalements cessent simplement
d'arriver, par exemple faute d'internet, il lui faut 11 minutes au plus. Votre
indicatif peut alors rester encore jusqu'à 60 minutes dans la liste. Le panneau
ne montre que ce qui est déjà public. C'est pourquoi n'importe qui d'autre peut
aussi l'intégrer avec votre indicatif.

## 10. Paramètres

*Settings*, à gauche de la barre d'état à côté de *Connect*, ouvre une fenêtre à part.
Les boutons du haut choisissent la page. Ils sont classés par ordre
alphabétique dans la langue choisie. *Rapport d'erreur*, *Enregistrement* et
*À propos* se trouvent à part, en bas à droite de la fenêtre. Échap ferme la fenêtre. StyXmtr retient sa taille et
sa position.

Si vous avez saisi quelque chose dans un champ sans le valider avec Entrée,
StyXmtr pose la question à la fermeture. *Appliquer* enregistre la valeur comme
Entrée, *Abandonner* garde l'ancienne, *Annuler* laisse la fenêtre ouverte.
Les cases à cocher et les listes déroulantes s'appliquent aussitôt. Si vous en
avez modifié une depuis l'ouverture de la fenêtre, StyXmtr pose aussi la
question à la fermeture : *Appliquer* conserve la modification, *Abandonner*
rétablit l'état de l'ouverture.

Dans **Apparence**, vous choisissez en haut la langue, qui change aussitôt, et
en dessous le thème (sombre, clair ou comme le système). Tous les nombres suivent aussi la langue, par exemple pour la virgule ou le point devant les décimales. Les fréquences du grand affichage, de la ligne sous le bandscope et du pied de fenêtre groupent toujours les milliers par une espace. Les noms de fichier et les journaux restent tels quels. Sous le titre **Bandscope**, vous réglez les **Lignes pour les annonces DX** au-dessus de la cascade et la **Hauteur du bandscope**.

Sous **Fenêtre principale**, vous choisissez un layout. StyXmtr fournit trois layouts standard : **Layout StyXmtr Def#1** empile toutes les zones les unes sous les autres. **Layout StyXmtr Def#2** et **Layout StyXmtr Def#3** montrent en haut, sous la cascade, un affichage et en dessous les commandes ; plus de détails au paragraphe 4.5. Une nouvelle installation démarre avec Def#2.
Chaque layout garde pour lui **Plein écran**, **Rangée de panneaux 1**, **Rangée de panneaux 2**, les deux ordres et **Modes dans le menu Mode**. Ce que vous
y réglez vaut pour le layout choisi à ce moment ; si vous changez de layout,
ces réglages changent avec lui.

En plus des trois layouts standard, vous pouvez créer les vôtres. Un layout comprend tout ce que vous réglez sur la page **Apparence** ; seuls **Langue**, **Thème de couleurs**, les réglages de **Vue fine** et les trois réglages de **Récepteurs Memory** valent toujours pour tous. Les colonnes de **User-Btn** en font aussi partie. Les layouts standard sont figés : tant que l'un d'eux est actif, les réglages de la page sont grisés et une ligne en orange dit pourquoi. Si vous cliquez malgré tout sur un réglage grisé, ici ou sur la page **User-Btn**, un avis s'ouvre : il faut d'abord créer votre propre copie. **Créer une copie** vous mène directement au champ du nom sous la sélection. Pour changer quelque chose, tapez un nom sous la sélection et cliquez sur **Enregistrer**. StyXmtr crée alors une copie du layout choisi sous ce nom et bascule dessus. Cela fonctionne comme les presets de l'égaliseur. Dès lors, votre layout garde chaque modification aussitôt. Choisissez un layout dans la liste et ses réglages s'appliquent tout de suite. **Enregistrer** avec le nom d'un layout propre l'écrase, **Supprimer** retire le layout propre choisi, puis le layout standard de sa forme de base s'applique de nouveau, Def#1 ou Def#2. Les layouts standard ne peuvent être ni écrasés ni supprimés. Au démarrage suivant, le layout choisi à la fermeture s'applique.

Quand le pointeur de la souris survole le grand bandscope, StyXmtr affiche à
côté la fréquence sur laquelle un clic accorderait. **Fréquence au pointeur de
la souris** fixe la précision : 1 Hz, 10 Hz, 100 Hz, 1 kHz, 10 kHz ou 100 kHz.
Un clic se cale alors sur ce pas et arrondit à la valeur la plus proche, vers
le haut ou vers le bas. Avec 1 kHz, 10 489 751,600 kHz devient
10 489 752,000 kHz. **Arrêt** masque l'affichage, et un clic accorde au hertz
près, comme avant. Par défaut : « Activé, pas de 1 Hz ».

La **Zone d’état** se trouve entre le Bandscope et le grand affichage de fréquence et montre d’un coup d’œil ce qui est réglé. La première ligne contient AF-Set 1 et 2, AF Mute, RX Mute, Mic Mute, Mic NR et EQ, puis bande et mode, ensuite filtre, NR, Auto notch, HW AGC et SQL, et enfin autant de récepteurs Memory que réglé sous **Récepteurs Memory**. La deuxième ligne contient Record et IQ Record, puis PTT, VOX, Roger beep et CW ID, ensuite QTOC, et enfin VFO A et VFO B, Split, RIT et XIT avec leur décalage, Auto-VFO et Auto-RIT. Un point sépare les groupes. Si la fenêtre est étroite, une ligne passe à la suivante. Ce qui est activé apparaît clair, ce qui est désactivé en gris. Ce qui est coupé apparaît en orange, un enregistrement en cours et PTT en émission en rouge, le décodeur QTOC en vert. Un récepteur Memory ne compte comme activé que tant qu’il est allumé. S’il garde le son, il apparaît en vert. Choisissez **État**, **Interactif** ou **Arrêt**. Avec **Interactif**, chaque nom se trouve dans un petit cadre qui devient bleu dès que la fonction est activée. Les tuiles sont cliquables ; elles commutent comme le bouton de la fonction. Si une fonction a plusieurs valeurs, chaque clic passe à la suivante, et après la dernière on recommence. Cela vaut pour la bande, le mode, le filtre, HW AGC et SQL. Un récepteur Memory occupé passe d’éteint à allumé, puis au son maintenu et de nouveau à éteint. **PTT** émet au premier clic et s’arrête au second. Ce qui n’est pas possible à ce moment ne réagit pas au clic. Avec **État**, la zone ne fait qu’afficher. La zone d’état fait partie de la disposition. Elle est désactivée dans les trois dispositions standard ; vous pouvez l’activer dans une copie personnelle. Ainsi votre disposition habituelle ne bouge pas.

Sous le titre **Colonne de commande** viennent **Instruments**, **Indicateurs de niveau** et **Inertie des indicateurs**. La section 4.2 explique l'effet d'Instruments, des indicateurs de niveau et de l'inertie. Ensuite viennent **Plein écran**, **Rangée de panneaux 1**, **Rangée de panneaux 2**, **Ordre de la colonne gauche** et **Ordre de la colonne droite**.

**Plein écran** occupe tout l'écran, sans barre de titre. Si la case
**StyXmtr démarre en plein écran** est cochée, StyXmtr démarre ainsi. La touche
**F11** l'active et le désactive à tout moment, mais seulement pour la session
en cours. Elle ne change pas la case. **Échap** quitte aussi le plein écran. Ensuite, StyXmtr
se trouve toujours dans la fenêtre normale à sa dernière taille, même s'il était agrandi avant. Comme le plein écran
n'a pas de bouton de fermeture, un bouton **Exit** apparaît alors en bas à droite de la barre d'état. Il demande confirmation avant de quitter, tout
comme **Ctrl+Q** (Cmd+Q sur Mac). Si StyXmtr émet, le PTT retombe d'abord.

Avec **Rangée de panneaux 2 : Un seul panneau à la fois**, les boutons d'Audio
à Voice-Keyer se comportent comme les touches de station d'un vieux poste de
radio : en enfonçant l'une, la précédente ressort. Un seul panneau de cette
rangée est donc ouvert à la fois, et un second clic sur le même bouton le
ferme. Cela vaut aussi pour le MIDI et la console. Dans Def#1, la case est décochée, et
l'on peut alors en ouvrir autant qu'on veut. Dans Def#2 et Def#3, elle est cochée. Si vous la cochez alors que
plusieurs sont ouverts, celui du haut reste ouvert.

Avec **Rangée de panneaux 1 : Un seul panneau à la fois**, il en va de même pour les affichages Synchro balise, Détail, Balise MM et Courbe du S-mètre. Sans la coche, tous les affichages ouverts se placent les uns sous les autres. Dans Def#1, la case est décochée, dans Def#2 et Def#3 cochée.

Sous **Modes dans le menu Mode**, vous décidez quels modes propose la liste
**Mode** de la barre latérale. Les modes décochés disparaissent seulement de
là ; ils restent accessibles par MIDI et rigctld. Le mode en cours reste
toujours dans la liste.

Juste en dessous se trouve la case **Mode Follow Bandplan**. Elle règle le mode selon le
plan de bande (section 5.1) et vaut pour tous les layouts.

Tout en bas de la page se trouve le titre **Récepteurs Memory**. **Nombre de récepteurs Memory** fixe combien de récepteurs la colonne du bord gauche affiche, de 1 à 8, toujours à partir de MR1. Le nombre fait partie du layout : Def#1 et Def#3 en montrent deux, Def#2 quatre. Sous **Câble audio virtuel**, vous pouvez donner à chaque récepteur affiché son propre câble vers un autre programme (section 6.4). Avec deux récepteurs dans la colonne, il y a deux champs ici aussi. En dessous, vous réglez d’un coup les petits bandscopes de tous les récepteurs Memory : **Niveau réf.** monte ou descend la courbe (−40 à +40 dB), **Plage** fixe combien de dB la hauteur montre (20 à 120 dB) et **Partage spectre | cascade** répartit la hauteur entre le spectre en haut et la cascade en bas (15 à 85 %). En usine valent 0 dB, 60 dB et 38 | 62 %, comme dans la vue détail. Ces trois valeurs n’appartiennent à aucun layout et se modifient aussi dans un layout standard.

Les colonnes à côté de la cascade sont divisées en groupes. Chaque groupe a un titre avec ▾ ou ▸ : Instruments, Band/Mode, Réception (Filter jusqu'à SQL), VFO (saisie de fréquence jusqu'à Auto-RIT), Audio (AF-Set 1 jusqu'à Mic Mute) et Transmit (VOX jusqu'à PTT). Un clic sur le titre replie le groupe ou le rouvre ; vous masquez ainsi ce dont vous n'avez pas besoin pour l'instant. StyXmtr retient quels groupes sont ouverts. Dans la forme de base de Def#1, la Rangée de panneaux 1 et la Rangée de panneaux 2 reçoivent aussi chacune un titre et se replient.

Avec **Ordre de la colonne gauche** et **Ordre de la colonne droite**, vous fixez ce qui figure dans les deux colonnes à côté de la cascade. Chaque colonne a sept places, la 1 en haut. Les numéros sont fixes à gauche, et à côté de chacun vous choisissez dans une liste : Instruments, Instruments RX, Instruments TX, Instruments d'état, Band/Mode, Réception, VFO, Audio, Transmit, GPO, dans la forme de base de Def#1 aussi Rangée de panneaux 1 et Rangée de panneaux 2, puis Clock Local, Clock UTC, Indicatif et Récepteurs Memory. Avec **–**, une place reste vide et les groupes du dessous remontent.

Dans une colonne, chaque groupe ne figure qu'une fois. Si vous choisissez un groupe qui se trouve déjà à une autre place de la même colonne, les deux échangent leurs places. Le même groupe peut en revanche figurer à la fois à gauche et à droite, par exemple VFO des deux côtés. Les deux montrent alors la même chose, et un clic sur le titre replie le groupe des deux côtés. Les récepteurs Memory n'existent qu'une fois : si vous les choisissez dans une colonne, ils quittent l'autre.

Chaque layout standard apporte sa propre répartition. Dans Def#1 et Def#2, la colonne droite contient 1 Clock UTC, 2 Instruments, 3 Band/Mode, 4 Réception, 5 VFO, 6 Audio, 7 Transmit. À gauche, Def#1 a Indicatif, Récepteurs Memory, Rangée de panneaux 1 et Rangée de panneaux 2, Def#2 a Clock Local et les récepteurs Memory. Def#3 répartit les instruments des deux côtés : à gauche Indicatif, Instruments RX, Band/Mode, Réception et Récepteurs Memory, à droite Instruments TX, VFO, Audio et Transmit. L'ordre vaut pour Classique et pour Groupes.

**Instruments RX** n'affiche que AF, Niveau, S et S/N, **Instruments TX** que ALC, MIC, PO et PTT. Les deux restent toujours affichés, même si les instruments basculent sinon entre réception et émission. **Instruments d'état** affiche Balise, FPGA et RF. Vous pouvez ainsi mettre par exemple les instruments d'émission dans la colonne gauche et ceux de réception dans la droite.

**Clock UTC** affiche la date et l'heure en UTC à la minute près, par exemple « 2026-12-13  21:47  UTC ». Ainsi, aucune heure fausse n'arrive dans le carnet de trafic. **Clock Local** affiche l'heure locale de votre ordinateur et indique aussi l'écart à UTC, par exemple « 13/12/2026  22:47  UTC+1 ». Vous pouvez placer l'une des deux horloges ou les deux, aussi l'une sous l'autre. **Indicatif** affiche votre indicatif dans la même police et la même taille que l'heure : celui saisi sous Radio, sinon celui de votre enregistrement. Avec *Groupes*, les trois ont comme les autres un titre pour les replier.

Vous repliez la colonne gauche avec le bouton **<** à gauche au-dessus du Bandscope et la dépliez avec **>**. Si rien ne figure dans la colonne gauche, la colonne et le bouton disparaissent.

![Paramètres, page Apparence.](images/fr/settings_display.png)

Dans **Audio**, vous choisissez un haut-parleur et un microphone pour **Jeu AF
1** et **Jeu AF 2** (paragraphe 4.1). En dessous se trouve la voie de données
pour USB-D et LSB-D avec un niveau fixe pour la sortie et l'entrée
(paragraphe 9.1). Réglée sur « comme le haut-parleur » ou «
comme le microphone », elle suit le jeu AF actif.
Séparément, vous y choisissez les cartes son et les niveaux pour CW-D et CW-R-D
(paragraphe 9.6).

Si vous branchez ou débranchez une carte son pendant que StyXmtr tourne, il
le remarque en 2 secondes au plus. Pas besoin de redémarrer. Les listes de
choix montrent tout de suite le nouvel état, et la barre d'état indique
pendant 8 secondes laquelle de vos cartes son a été débranchée ou branchée. Si
le haut-parleur choisi disparaît, StyXmtr continue sur la sortie par défaut du
système et y revient dès qu'il est de retour. Le microphone n'a pas de
remplaçant : tant qu'il manque, l'émission reste bloquée jusqu'à ce qu'il soit
rebranché. Si vous le débranchez pendant une émission, StyXmtr relâche le PTT
aussitôt. Tous les autres changements attendent la fin de l'émission.

En dessous, sous **Enregistrements (Recording)**, vous fixez le dossier des
enregistrements et s'ils sont enregistrés en WAV ou en MP3 (paragraphe 7.7).
Pour l'I/Q, vous y choisissez 16 ou 32 bits et si StyXmtr découpe
l'enregistrement en parties de 1 ou 2 Go.

Dans **Radio**, tout en haut se trouve la **radio** utilisée,
avec sa connexion (paragraphe 3.1).

![Paramètres, page Radio, avec la radio en haut.](images/fr/settings_trx.png)

En dessous se trouve le groupe **Pluto**. Il réunit ce que StyXmtr règle dans
l'appareil lui-même, dans cet ordre : correction de l'horloge, fréquence
d'échantillonnage, puissance maximale, mode 2R2T, calibrer la réception et tampon
d'émission. En dessous se trouve le groupe **StyXmtr**. Ce qu'il contient n'agit
que dans StyXmtr ou par la fréquence du LO que StyXmtr donne au Pluto. StyXmtr
retient toutes les valeurs de ces deux groupes pour chaque radio séparément.

La **correction de l'horloge** règle l'horloge de référence du Pluto. Le Pluto
tire de cette seule horloge la réception, l'émission et la fréquence
d'échantillonnage ; si son quartz s'écarte, réception et émission s'écartent
ensemble. Vous saisissez la correction en ppm, de −100 à +100. Sur QO-100,
1 ppm représente environ 0,74 kHz en réception et 2,4 kHz en émission. Quand le
Pluto est connecté, le champ affiche ce qui se trouve en ce moment dans le
Pluto, même si un autre programme l'a écrit. La ligne en dessous donne la même
valeur en hertz. Le Pluto garde une correction jusqu'à ce qu'il soit hors
tension, c'est-à-dire jusqu'à ce que vous le débranchiez de l'USB et de son
alimentation.

StyXmtr écrit une valeur modifiée à la prochaine connexion. Si le Pluto est
connecté, StyXmtr se reconnecte brièvement pour cela, jamais au milieu d'une
émission. Avec la case **Beim Verbinden anwenden** (appliquer à la connexion),
StyXmtr écrit votre valeur à chaque connexion, 0 compris. Ainsi votre valeur
s'applique toujours, quel que soit le programme utilisé avant. Si vous cochez
la case pendant que le champ affiche une valeur venant du Pluto, StyXmtr
reprend exactement cette valeur. Le Pluto compte en hertz entiers ; après
l'écriture, le champ affiche donc une valeur arrondie à environ 0,025 ppm.

Si l'horloge interne s'écarte de plus de 100 ppm de 40 MHz, StyXmtr n'émet
pas, car la fréquence d'émission serait alors très loin. Si le Pluto est
asservi à une référence externe, par exemple un GPSDO, il faut 0 ici. Une
correction désaccorderait la référence précise, et la ligne sous le champ le
signale. La correction de l'horloge n'est pas la même chose que l'offset RX.
L'offset RX compense surtout l'écart du LNB et n'agit que dans StyXmtr ; la
correction de l'horloge agit dans le Pluto lui-même. Si vous utilisez les deux,
corrigez d'abord l'horloge, puis déterminez de nouveau l'offset RX.

La **Fréquence d'échantillonnage** fixe la vitesse à laquelle le Pluto
échantillonne, en réception et en émission. La cascade en montre environ 80 %.
Vous avez le choix entre 0,768 MS/s (économe), 1,344 MS/s (standard), 2,304 MS/s
(large) et 3,072 MS/s (très large). Économe soulage un ordinateur faible ou une
liaison lente vers le Pluto. Sur QO-100, la cascade ne montre alors plus tout le
transpondeur, et le LO se place dans un trou entre les balises au lieu d'en
dessous. Large et très large montrent davantage de 2 m, 70 cm et des bandes
supérieures. Elles demandent nettement plus de puissance de calcul, souvent trop
sur le Raspberry Pi. Vide, la valeur de la configuration s'applique. Une
nouvelle installation inscrit 0,768 MS/s, car cette fréquence arrive entièrement
même par une liaison lente. Si le Pluto est connecté, StyXmtr se reconnecte
brièvement après une modification, jamais au milieu d'une émission. Si la
liaison vers le Pluto ne suit pas la fréquence choisie, la barre du bas indique
ce qui arrive réellement. Le son se coupe alors et la balise ne s'accroche pas.
Dans ce cas, choisissez une fréquence plus basse. Lors de nos essais, un Pluto
avec un ancien adaptateur réseau USB sur un port 100 Mbit n'a tenu que jusqu'à
1,344 MS/s. Avec un adaptateur gigabit sur un port gigabit, les deux sens sont
arrivés presque en entier à 2,304 MS/s ; à 3,072 MS/s, seuls 85 % environ du
flux d'émission passaient. Si le flux d'émission s'interrompt brièvement, un
tampon d'émission plus grand nous a aidés (voir plus bas).

StyXmtr mesure le flux d'émission de la même manière. Si trop peu
d'échantillons d'émission arrivent au Pluto, la barre d'état affiche
*Émission : le Pluto ne reçoit que …*. Le signal émis se coupe alors et
s'élargit, même si la réception est propre. Là aussi, une fréquence plus basse
aide. Pour le flux d'émission, la barre d'état n'affiche pas les courts
blocages. De temps en temps, le Pluto retient un bloc d'émission un peu plus de
0,2 s. Le tampon d'émission comble ce trou, le flux rattrape ensuite son retard,
et rien ne manque sur la fréquence. Ces blocages figurent seulement dans le
journal. L'avertissement n'apparaît que si trop peu d'échantillons d'émission
arrivent pendant plus de 20 s.

Si la fréquence la plus basse de 0,768 MS/s est déjà réglée, il n'y en a pas de
plus petite. La barre d'état dit alors que l'ordinateur ou la liaison ne suit
pas, et indique la part de l'ordinateur que StyXmtr utilise en ce moment. En
survolant le texte, vous voyez aussi la charge de tous les programmes ensemble.
Si l'ordinateur est chargé, fermez d'autres programmes et réglez le mode
d'alimentation sur les performances maximales ; un portable, sur secteur. Sinon
la liaison est en cause : reliez le Pluto directement en USB ou par un réseau
plus rapide. Un rapport d'erreur (chapitre 15) indique processeur, mémoire et
charge.

Vient ensuite la **Puissance maximale** : c'est ce qu'émet le Pluto à 100 % de
PWR et de la puissance TX-Tune, de −35 à 0 dBm. Si le champ est vide,
c'est 0 dBm qui s'applique. C'est la limite que la voie d'émission
reprend à la connexion et conserve ensuite. Si le Pluto est connecté, StyXmtr se
reconnecte brièvement après une modification, jamais au milieu d'une émission. À
côté du champ, vous voyez quelle valeur est en vigueur. Une nouvelle installation inscrit 0 dBm. Depuis la 0.7.1b10, StyXmtr émet plus fort qu'avant à puissance maximale égale, d'environ 12 dB à 0,768 MS/s et d'environ 6 dB à 1,344 MS/s et au-delà. Si un amplificateur suit le Pluto, vérifiez la puissance avant votre première émission.

Le **mode 2R2T** est prévu pour un Pluto à deux voies de réception et deux
voies d'émission ; il est désactivé d'usine. Le firmware du Pluto doit être en
`2r2t` (`fw_setenv mode 2r2t`, puis redémarrer). Avec la coche, *ANT RX1/RX2*
et *ANT TX1/TX2* apparaissent dans la barre latérale au-dessus de Band et Mode,
et StyXmtr retient le choix pour chaque bande (paragraphes 5.5 et 7.2). Sans la
coche, il n'y a pas de choix : le Pluto reçoit toujours sur RX1 et émet sur TX1,
même si RX2 ou TX2 était choisi avant. Le choix mémorisé par bande est conservé
et s'applique de nouveau dès que vous cochez la case. Si le Pluto est connecté,
StyXmtr se reconnecte brièvement.

En dessous se trouve **Calibrer la réception**. StyXmtr mesure pendant
environ une demi-minute le gain et le plancher de bruit face au transpondeur
occupé. La parabole doit être en place et les balises doivent être visibles.
StyXmtr coupe brièvement pour cela une connexion existante et la rétablit
ensuite. Il n'émet jamais pendant ce temps. Avec *Appliquer la mesure*, le
résultat s'applique dès maintenant. L'affichage S/N, le squelch et la limite
de la régulation audio en dépendent. La mesure retient aussi comment le bruit
diminue vers les bords du transpondeur, moins sensible à cet endroit. S/N
calcule ainsi partout par rapport au bruit de la fréquence réglée, et un canal
libre affiche environ 0 dB même près du bord. Si vous avez calibré la dernière
fois avec une version plus ancienne, calibrez une nouvelle fois. La mesure ne
vaut que pour la fréquence d'échantillonnage de la calibration. Le plancher de
bruit par hertz se déplace avec les filtres d'une autre fréquence. Après un
changement de fréquence d'échantillonnage, calibrez donc à nouveau. Jusque-là,
une note avec les deux fréquences s'affiche sous le bouton, et le journal le
signale à la connexion. La mesure se fait toujours sur le transpondeur QO-100.
L'Airspy HF+ ne l'atteint pas avec un LNB courant, et StyXmtr l'indique alors. Avec un
RTL-SDR, elle ne vaut que si la clé est reliée au LNB de votre parabole QO-100.
Cela marche aussi avec un service en réseau, par exemple
un Pi utilisé comme pont. C'est alors l'ordinateur du Pluto qui mesure ; ce PC
garde les valeurs et les envoie à chaque connexion. Il faut pour cela au moins
la version 0.8.4b6 sur les deux ordinateurs.

En dessous se trouve le **Tampon d'émission**, la réserve dans le flux
d'émission vers le Pluto, de 60 à 500 ms. Si le réseau vers le Pluto bloque, par
exemple en Wi-Fi, le Pluto manque d'échantillons pendant l'émission. Chaque trou
de ce genre perce le signal, et le correspondant vous entend distordu ou haché.
Le rapport d'erreur montre alors un `tx_underflows` qui augmente. Dans ce cas,
augmentez la valeur, par exemple à 300 ms. Plus de réserve signifie un peu plus
de retard à l'émission. Vide, c'est la valeur de la configuration qui
s'applique. Si le Pluto est connecté, StyXmtr se reconnecte brièvement après une
modification, jamais au milieu d'une émission. Une nouvelle installation inscrit
300 ms.

Le groupe StyXmtr commence par **Bandes et convertisseurs**, avec un convertisseur
d'émission et un de réception en MHz par bande. Un champ vide signifie : pas de
convertisseur. Pour QO-100, c'est ici que va l'oscillateur du LNB, tel qu'il est
inscrit sur le LNB, en général 9750, parfois 10000 ou 10600. Vide, c'est la
valeur de la configuration qui s'applique. Si le Pluto est connecté, StyXmtr se
reconnecte brièvement après une modification, jamais au milieu d'une émission.

Si vous émettez sur QO-100 par un convertisseur élévateur, saisissez son oscillateur
comme convertisseur TX. Avec une entrée sur 70 cm, c'est en général 1968 MHz, sur 2 m
2256 MHz. Le Pluto émet alors sur 432 ou 144 MHz, et le convertisseur porte le signal
à 2400 MHz. Vous réglez et lisez toujours la liaison descendante, et les limites de
bande et la protection de la balise restent les mêmes. Si le champ reste vide, le
Pluto émet lui-même sur 2400 MHz. StyXmtr refuse les valeurs qui ne mènent pas sur
2 m ou 70 cm.

Une modification du convertisseur TX laisse la puissance maximale telle quelle.
Avant la première émission, vérifiez donc quelle puissance l'entrée du convertisseur
demande et supporte, et réglez la puissance maximale en conséquence. Si le convertisseur passe en émission
par +12 V sur la ligne FI, cette tension ne doit pas atteindre le Pluto. La correction
par balise ne compense que la réception. Si l'oscillateur du convertisseur est décalé,
corrigez-le avec l'offset TX ou avec QTOC.

La **Compensation d'offset** aide les stations dont la réception ou l'émission
est décalée d'une valeur fixe, comme dans SDR Console. Vous entrez l'**Offset
RX** et l'**Offset TX** en Hz, chacun avec sa case, de −100000 à +100000 Hz.
L'offset RX décale tout ce qui est reçu : si la balise apparaît 500 Hz trop bas,
entrez +500. Démodulateur, spectre, cascade et balise bougent ensemble, et sur
QO-100 tout le transpondeur reste visible. StyXmtr émet décalé de l'offset TX :
si votre signal arrive 300 Hz trop haut, entrez −300. L'offset TX s'applique
aussitôt. Pour l'offset RX, StyXmtr se reconnecte brièvement si le Pluto est
connecté.

Pour le signe, la règle est simple : reprenez l'**Écart** qu'affiche la zone de
synchronisation balise (paragraphe 8.1) avec le même signe. S'il affiche
−23000 Hz, entrez −23000. Si le champ contient déjà un offset RX, ajoutez-y
l'écart affiché.

Sur QO-100, StyXmtr place le LO de réception 25 kHz sous le transpondeur. Le
pic continu du Pluto reste ainsi hors de la bande. Si le LNB dérive en cours
d'utilisation, la bande glisse dans la fenêtre échantillonnée. À 1,344 MS/s il
ne reste que 12,6 kHz de réserve en haut ; au-delà, vous n'atteignez plus le
bord supérieur de la bande. StyXmtr fait donc suivre le LO de réception lui-même.
Quand la balise accrochée montre pendant 3 s qu'il reste moins de 3 kHz de
réserve en haut ou en bas, StyXmtr repositionne le LO, une fois. Vous entendez
une courte coupure, la balise reste accrochée et le journal indique l'ancien et
le nouveau LO. Pendant que vous émettez, que QTOC tourne ou qu'un enregistrement
I/Q tourne, StyXmtr attend. Votre offset RX reste inchangé.

En dessous se trouve la **Correction par balise**, active d'usine. StyXmtr
mesure la balise et compense ainsi la dérive du LNB en réception et dans la
cascade. Si le Pluto et le LNB sont calés sur une référence GPS, vous n'en avez
pas besoin. Sans la coche, un faux accrochage de la balise, par exemple dû à des
perturbations ou à une balise faible, ne peut plus décaler la fréquence de
réception. La mesure continue : Beacon sync affiche le décalage avec la mention
« correction désactivée », le S-mètre garde la balise comme référence S9 et la
balise MM continue de tourner. La coche s'applique aussitôt, et seulement à la
radio choisie. Au lieu de « accrochée », la balise affiche alors « Correction
désactivée », avec un point gris.

En dessous se trouve **Niveau sans balise**. Sur 2 m, 70 cm, 23 cm et 13 cm,
aucune balise ne sert de référence. On y applique S9 = −93 dBm selon la
Recommandation R.1 de l'IARU Région 1. StyXmtr estime le niveau d'entrée à
partir du gain RF et d'une valeur nominale du Pluto. Cette valeur nominale n'a
pas été mesurée, et chaque Pluto s'en écarte un peu. Si vous disposez d'un
signal de niveau connu, ajustez ici l'affichage en dB : si StyXmtr affiche
trop peu, augmentez la valeur, sinon diminuez-la. La correction s'applique
immédiatement, de −30 à +30 dB.

À la fin de la page se trouve le groupe **Pour toutes les radios**. Ce qu'il
contient vaut pour toutes les radios : ordinateurs peu puissants, indicatif,
minuterie PTT, excursion FM et FreeDV. L'excursion FM est expliquée au paragraphe
5.5.

**Ordinateurs peu puissants** n'a qu'un bouton, **Preset**. Il est prévu pour les
ordinateurs que StyXmtr pousse à leur limite, un ancien portable par exemple. Un
clic règle tout sur la charge de calcul la plus faible : fréquence
d'échantillonnage 0,768 MS/s, Resolution coarse, tous les Memory-Receiver éteints,
ainsi que QTOC-Decode, Transcription, CW Decoder, HamDRM, ALT-Modem et Mic NR. Mic
NR ne s'éteint que dans l'AF-Set choisi. Le tampon d'émission passe à 500 ms. Cela
n'économise pas de calcul, mais donne à un ordinateur lent une réserve contre les
trous à l'émission ; en contrepartie, les autres vous entendent un peu plus tard.
Comme la fréquence d'échantillonnage change, StyXmtr se reconnecte brièvement. Les
Memory-Receiver gardent leur fréquence et leurs réglages ; un clic sur MR1 à MR8
les rallume. Il n'y a pas de bouton pour revenir en arrière. Ce que vous voulez
retrouver, vous le réglez à nouveau à la main. Le preset ne touche pas au mode,
pour ne pas perturber un QSO en cours. RADE demande toutefois de la puissance de
calcul en plus.

**Indicatif** est votre propre indicatif, 3 à 10 caractères parmi lettres,
chiffres, / et -. QTOC l'envoie dans le signal de mesure (section 7.1). Si le
champ reste vide, StyXmtr prend l'indicatif enregistré, qui s'affiche alors en
gris dans le champ.

Vient ensuite la **minuterie PTT**, de 0 à 15 minutes, 5 en usine. StyXmtr émet
au plus cette durée d'affilée, quel que soit ce qui enclenche le PTT : le
bouton, la touche **^**, le VOX, la pédale, le MIDI, la console, rigctld ou le
Tune. Ensuite il revient en réception, et l'appui suivant émet à nouveau. La
barre **PTT** sous les instruments montre le temps restant. Avec 0, la
minuterie PTT est désactivée. StyXmtr ne surveille alors plus du tout la durée
d'émission, et la responsabilité vous revient. Un changement prend effet
aussitôt, sans reconnexion au Pluto, même pour une émission en cours.

Tout en bas se trouve **FreeDV**. Par défaut, RADE et RADE V2 restent dans le
segment DIGI du plan de bande, de 10489,580 à 10489,650 MHz. Si le VFO en
sort, StyXmtr passe en USB. Cochez *FreeDV sur tout le transpondeur NB* et tout
le transpondeur bande étroite de 10489,500 à 10490,000 MHz est permis. Ce n'est
qu'en dehors que le mode devient USB. De plus, le passage en RADE ou RADE V2 ne
saute plus sur la fréquence d'appel 10489,640 MHz ; la fréquence reste.

**Commande IO** est prévu pour les relais USB. StyXmtr en connaît deux sortes : les
modules à puce CH340, par exemple le LCUS-1, le LCUS-2 ou le LCUS-4, et les cartes à
ATtiny45 (TINY45). Vous pouvez brancher plusieurs modules à la fois, y compris des
deux sortes. Chaque relais commute un amplificateur ou un séquenceur, suit la
connexion au Pluto ou dépend d'un bouton de la fenêtre principale.

Tous les modules figurent dans un tableau, avec une ligne par relais. À l'ouverture de
la page et avec *Rechercher*, StyXmtr regarde ce qui est branché sur l'USB, et le
tableau grandit en conséquence. Rien n'est activé pour autant : c'est vous qui le
faites avec la coche sous *Actif*. Un CH340 peut en effet aussi se trouver dans un
manipulateur CW.

- **Type** et **Port** disent de quel module il s'agit : pour le CH340 le port, par
  exemple `COM7`, pour le TINY45 son numéro de série de cinq caractères. Si vous lisez
  « absent », un module actif n'est pas branché en ce moment.
- **Nombre** est le nombre de relais du module : 1, 2, 4 ou 8. Le TINY45 l'indique
  lui-même.
- **Événement** et **Délai** se règlent pour chaque relais séparément. Plusieurs
  relais peuvent avoir le même événement.

Si un module manque dans la liste parce qu'il a une autre puce, saisissez son port
sous le tableau et cliquez sur *Ajouter*. Pour l'événement, vous avez le choix :

- **PTT** : le relais colle pour émettre. Le délai est le temps entre le collage et la
  puissance, de 30 à 2000 ms. Si votre amplificateur met plus de temps à commuter,
  augmentez-le ici. Moins de 30 ms n'est pas possible, le contact en a besoin.
- **CONNECT** : le relais colle dès que StyXmtr est connecté au Pluto et retombe à la
  déconnexion. Vous pouvez ainsi allumer l'alimentation de l'amplificateur. Le délai est
  le temps entre la connexion et le collage, de 0 à 60000 ms.
- **GPO 1** à **GPO 8** : le relais suit le bouton de ce nom. Vous commutez ainsi une
  antenne, par exemple, ou vous allumez le préamplificateur. Le délai est le temps
  entre le clic et le collage, de 0 à 60000 ms. À l'arrêt, le relais retombe aussitôt.
  Si vous donnez le même GPO à plusieurs relais, un bouton les commute tous ensemble.

*Tester* fait coller les relais de ce module une demi-seconde sans émettre. Vous
découvrez ainsi quel module se trouve sur quel port ; la coche sous *Actif* n'est pas
nécessaire pour cela. Le test laisse de côté les relais en service : les relais
CONNECT tant que le Pluto est connecté, et ceux d'un GPO allumé.

![Paramètres, page Commande IO.](images/fr/settings_ptt.png)

En émission, le relais colle d'abord, la puissance ne suit qu'après son délai. Si
plusieurs relais PTT ont des temps différents, même sur des modules différents, celui
au plus long délai colle en premier et la puissance les attend tous. Avec 200 et 50
ms, le second colle 150 ms après le premier. Si vous relâchez la PTT avant, les relais
retombent et aucune puissance ne sort. Au relâchement, le Pluto devient d'abord muet,
puis tous les relais PTT retombent. Le contact ne commute donc jamais sous HF. Le
firmware PlutoDVB2 continue de commuter sa propre sortie PTT selon la puissance. En
réseau, une liste à part s'applique, voir le paragraphe suivant. Si vous modifiez un
réglage des relais, StyXmtr se reconnecte et les relais CONNECT retombent brièvement.
Les GPO allumés s'éteignent. Si un module avec des relais CONNECT manque à la
connexion, StyXmtr réessaie toutes les cinq secondes et les autres modules ne
l'attendent pas. S'il manque un module avec des relais PTT, StyXmtr n'émet pas. Si
StyXmtr plante, les relais collés le restent jusqu'à ce que vous débranchiez le module
de l'USB. Le Pluto lui-même est alors muet. Sous Linux, l'utilisateur doit faire
partie du groupe `dialout` ; sur le Raspberry Pi, c'est le cas d'origine.

En réseau (*Pluto via StyXmtr-Bridge*, section 3.1), le service commute les
relais de son propre ordinateur, par exemple le Raspberry Pi près de la
parabole. La page Commande IO affiche alors une liste à part avec les modules
de cet ordinateur. Elle existe à côté de la liste de ce PC, et les deux
restent enregistrées. *Rechercher* interroge le service, il faut donc être
connecté. Saisissez un port à la main tel que l'ordinateur du service le
nomme, sous Linux par exemple `/dev/ttyUSB0`. En réseau aussi, un relais suit
PTT, CONNECT ou un bouton GPO. Les boutons GPO ne commutent alors que les
modules de l'ordinateur du service, et les modules de ce PC restent au repos.
Quand la connexion au service se termine, tous les relais y retombent, ceux
d'un GPO aussi. *Tester* colle le relais du service pendant 0,5 s, et le
module doit pour cela avoir *Actif* coché. Tout cela ne fonctionne qu'avec la
StyXmtr-Bridge ; le service de LogRunner ne connaît pas les relais.

Les boutons des GPO se trouvent dans le groupe **GPO**, deux par rangée. En usine,
StyXmtr ne l'affiche pas. Choisissez-le sous **Apparence** dans l'ordre de la colonne
gauche ou droite, ou sous **User-Btn** pour l'une des colonnes de cette zone. Les deux
ne sont possibles que dans un layout à vous, pas dans les trois layouts standard. Un
clic allume, le cadre bleu l'indique, le clic suivant éteint. Un bouton sans relais
reste gris.

Les GPO fonctionnent aussi sans connexion au Pluto et restent allumés quand StyXmtr se
reconnecte. Au démarrage, ils sont toujours tous éteints, et quand vous quittez le
programme, leurs relais retombent. Si un relais ne se laisse pas commuter, le bouton
s'éteint et la barre d'état en bas donne la raison.

Les cartes **TINY45** se présentent sur le PC comme périphérique USB « USBRelay1 », «
USBRelay2 », « USBRelay4 » ou « USBRelay8 » et n'ont pas besoin de port série. Elles
savent faire une chose que le CH340 ne sait pas : elles signalent quels relais ont
collé. StyXmtr le vérifie après la commutation. Si un relais PTT reste ouvert, aucune
puissance ne suit et StyXmtr signale l'erreur. *Tester* relit aussi l'état. Sous
Linux, l'utilisateur doit avoir accès à `/dev/hidraw*`. `install.sh` crée la règle
udev nécessaire, donc sur le Raspberry Pi cela fonctionne d'origine. Si *Port* affiche
« illisible », c'est en général cet accès qui manque.

Encore une remarque sur plusieurs CH340 sous Linux : des noms comme `/dev/ttyUSB0` et
`/dev/ttyUSB1` peuvent être échangés après un redémarrage. Le mauvais module
commuterait alors. Dans ce cas, saisissez sous le tableau les noms fixes de
`/dev/serial/by-path/` et laissez les lignes `ttyUSB` sans coche.

En dessous vient la **pédale**. Elle se branche sur un adaptateur USB-série à
puce FTDI et passe en émission comme le bouton PTT, y compris en réseau
(RemoteRig). Le PC ne peut lire que les entrées CTS, DSR et DCD. RTS et DTR
sont des sorties, StyXmtr les garde toutes deux à « actif ». La pédale apporte
ainsi sa propre tension : elle relie RTS à CTS (DB9 : broches 7 et 8) ou DTR à
DSR (broches 4 et 6). Avec un câble FTDI au niveau TTL, la pédale met
simplement CTS à la masse. Cochez *PTT par pédale* et choisissez l'entrée sous
*Ligne*. *Automatique* prend le seul adaptateur FTDI branché ; sinon,
choisissez ou saisissez le port (Windows `COM5`, Linux `/dev/ttyUSB1`, macOS
`/dev/cu.usbserial-…`).

*Maintenir* émet tant que le pied reste sur la pédale. *Verrouillé* bascule
entre émission et réception à chaque appui. Dans les deux cas, l'émission s'arrête au plus tard avec la minuterie PTT sous *Radio*
(5 minutes en usine).
Pour un contact normalement fermé, cochez *Inverser*. La ligne en dessous
indique en direct si la pédale est relâchée ou enfoncée : vous vérifiez ainsi
le câblage sans Pluto. Si le pied est déjà sur la pédale au démarrage ou au
branchement de l'adaptateur, StyXmtr n'émet qu'après un premier relâchement.
Si vous débranchez l'adaptateur, StyXmtr repasse aussitôt en réception.

Sous **Repères fréq.** se trouve le tableau des repères verts au-dessus de la
cascade. Chaque ligne comporte une case **Affichage**, la **Fréquence** en kHz,
**Mode**, **Filtre** et **NR**,
le **Repère**, c'est-à-dire le mot court au-dessus de la cascade, et une
**Description** pour l'info-bulle. Toutes les valeurs sont modifiables, y
compris celles des cinq lignes prédéfinies. **Ajouter** crée une ligne à vous,
avec la fréquence sur laquelle se trouve le VFO. Dès que vous lui donnez un
repère, elle apparaît au-dessus de la cascade. Un clic sur le repère
règle aussi ce que vous choisissez sous **Mode**, **Filtre** et **NR**. Avec
« – », le réglage reste tel quel. En USB-D, LSB-D, CW-D, CW-R-D et RADE, StyXmtr
gère lui-même le filtre et la NR, et les deux champs sont grisés. Le bouton **Supprimer** retire une
ligne. **Valeurs par défaut** rétablit les cinq lignes prédéfinies, les vôtres
restent. Le
tableau vaut pour tous les layouts.

Dans **User-Btn**, vous composez la zone derrière le bouton **User-Btn**. Le bouton se trouve dans la rangée de panneaux 2, entre Tune et Voice-Keyer, et ouvre une zone de colonnes côte à côte. **Nombre de colonnes** fixe combien il y en a, d'une à cinq ; en usine trois. Normalement, les colonnes se partagent la largeur à parts égales. Cochez **Les commandes gardent leur largeur standard** et chaque colonne devient aussi large que la colonne droite, avec un récepteur Memory aussi large que la gauche. Les colonnes se placent alors au milieu, avec autant d'espace libre à gauche qu'à droite. Chaque colonne a trois places, l'une sous l'autre. Pour chaque place, vous choisissez l'un des groupes qui peuvent aussi figurer dans la colonne gauche ou droite, par exemple VFO, Audio ou Transmit, ou un seul récepteur Memory. Avec **–**, une place reste vide et les groupes du dessous remontent. Dans une colonne, chaque groupe n'apparaît qu'une fois : si vous en choisissez un qui y est déjà, les deux places s'échangent. Le même groupe peut en revanche figurer dans plusieurs colonnes et en même temps dans une colonne latérale ; tous affichent la même chose. Les récepteurs Memory ne figurent pas dans la liste comme groupe entier, mais un par un : **Récepteur Memory MR1**, **MR2**, etc., autant que l'indique **Nombre de récepteurs Memory** sous Apparence. Avec 4, vous trouvez MR1 à MR4. Un récepteur affiche dans la zone User la même chose que dans sa colonne et s'utilise de la même façon. Une colonne que vous masquez garde son choix pour plus tard. En usine, Réception, Transmit et Audio se suivent côte à côte, un groupe par colonne. Chaque disposition garde son propre choix et sa case.

Sous **Boutons du groupe GPO**, vous donnez vos propres noms aux huit boutons GPO, par exemple « Antenne 2 m ». Si vous laissez un champ vide, le bouton garde son nom GPO 1 à GPO 8. Les noms valent pour tous les layouts. Le relais commuté par un bouton se règle sous **Commande IO**.

Dans **StyXmtr-Reporter**, vous décidez si StyXmtr publie sur internet votre
fréquence de réception sur QO-100 et si les indicatifs des autres stations
apparaissent au-dessus de la cascade. À l'origine, les deux sont désactivés.
**Afficher la liste** ouvre la fenêtre avec toutes les stations (section 9.10).

Dans **Interfaces**, vous activez la sortie rigctld, le serveur TCI et le
partage avec LogRunner, avec l'adresse et la clé à recopier. **MIDI** configure un contrôleur MIDI
(section 9.4), **Console** la Logitech MX Creative Console sans Logi Options+
(section 9.5.1). **Enregistrement** montre
l'état et le champ pour la clé.

**À propos** affiche la version, les dossiers de données et les composants
fournis. C'est aussi là que vous cherchez une nouvelle version et la
téléchargez (section 2.4).

**Rapport d'erreur** rassemble tout ce dont l'auteur a besoin pour trouver
une panne (chapitre 15).


## 11. Enregistrement

StyXmtr est gratuit. Une **bêta** fonctionne 90 jours à partir de sa
compilation et ne demande pas d'enregistrement. 14 jours avant la fin, elle
le rappelle, et ensuite elle ne démarre plus qu'avec l'avis de la nouvelle
version.

Une **version complète** fonctionne 30 jours sans enregistrement. Ensuite,
elle a besoin d'une clé. Vous vous enregistrez avec votre indicatif et votre
adresse e-mail sur le site web et recevez une clé qui commence par `PT1-`.
Saisissez-la dans la fenêtre de démarrage ou dans *Paramètres >
Enregistrement*. Le plus simple est de la copier depuis l'e-mail et de la
coller dans le champ avec Ctrl+V ou avec le bouton droit de la souris
(*Coller*). StyXmtr retire lui-même les espaces et sauts de ligne de l'e-mail. La clé n'expire jamais, et StyXmtr la vérifie sans
internet. Une clé pour LogRunner (`LR1-`) ne convient pas ici, StyXmtr a
besoin de la sienne.

L'enregistrement ne coûte rien et ne vous engage à rien. Nous l'utilisons
uniquement pour savoir qui utilise StyXmtr. Le haut de la page
*Enregistrement* le rappelle aussi.

Sous le bouton *S'enregistrer (site web)* se trouve la section **Soutien**. Si
StyXmtr vous facilite le trafic, un café virtuel fait toujours plaisir. Les
boutons *Offrir un café (Ko-fi)* et *Soutenir via PayPal* ouvrent la page dans
le navigateur, et les deux adresses figurent en clair en dessous.


## 12. Outils

### 12.1 Calibrer en ligne de commande

`styxmtr-calibrate` fait la même mesure que *Calibrer la réception*, par
exemple pour le Pi près de la parabole. Il n'émet jamais.

```
styxmtr-calibrate --config <fichier.json>
```

Sans `--apply`, il affiche seulement. Avec `--apply`, il inscrit le gain et le
plancher de bruit dans le fichier indiqué. Fermez StyXmtr auparavant pour que
le Pluto soit libre.

### 12.2 La StyXmtr-Bridge

`styxmtr-service --net` est la StyXmtr-Bridge pour le Pi près de la
parabole, comme au paragraphe 2.3. Elle parle le même protocole de ligne que le
service de LogRunner.


## 13. Ligne de commande

| Option | Effet |
|---|---|
| `--config <fichier>` | configuration propre au lieu de celle de LogRunner |
| `--uri <uri>` | calculer directement sur cet appareil |
| `--remote <hôte[:port]>` et `--token <t>` | se connecter à une StyXmtr-Bridge |
| `--no-tx` | bloquer l'émission |
| `--rigctld`, `--rigctld-port <n>` | activer la sortie rigctld |
| `--tci`, `--tci-port <n>` | activer le serveur TCI (port 50001 ou celui indiqué) |
| `--share`, `--share-port <n>`, `--share-lan` | partager avec LogRunner ; avec `--share-lan` aussi sur le réseau et pas seulement sur le même PC |
| `--muted`, `--no-audio` | démarrer muet, ou sans aucun son |
| `--version` | afficher la version |
| `--diagnose` | écrire le rapport d'erreur dans un fichier et l'ouvrir, sans interface (chapitre 15) |


## 14. Quand quelque chose ne marche pas

**« libiio nicht gefunden » (libiio introuvable)** : sous Windows et sur Mac,
libiio fait partie de StyXmtr. Si elle manque, l'installation est incomplète :
réinstallez StyXmtr. Sur le Pi, c'est le paquet `libiio0` qui manque.

**Le Pluto ne s'ouvre pas** : vérifiez l'adresse dans *Paramètres > Radio*. Si LogRunner ou un service tient déjà le Pluto, il est occupé.

**Sur Mac, StyXmtr ne trouve pas le Pluto** : autorisez le réseau local dans
*Réglages Système > Confidentialité et sécurité* (paragraphe 2.2).

**« Émission bloquée »** : vous avez lancé StyXmtr avec `--no-tx`.

**Impossible d'émettre en CW, AM ou FM sur QO-100** : c'est voulu, voir le
chapitre 7.
Avec un programme CW, vous émettez en CW-D ou CW-R-D aussi sur QO-100
(paragraphe 9.6).

**Impossible de choisir l'unité S, dBm ou dBµV** : sur QO-100, la balise n'est
pas encore accrochée. Sur une bande directe, la fréquence est inférieure à
144 MHz, où aucune référence S9 n'est définie.

**HamDRM ne trouve pas d'image** : vérifiez que vous êtes en USB et que NR et
Auto notch sont coupés. S'il reste des trous, REQ Missing aide (section
7.8).

**« Port … ist auf diesem PC belegt »** ou **« Port … nicht frei »** (port
occupé) pour la sortie rigctld, le serveur TCI ou le partage : un autre programme utilise déjà
le port, par exemple un LogRunner en cours d'exécution.

**Pas de son** : vérifiez dans *Paramètres > Audio* quel haut-parleur est
choisi, et si AF Mute est activé.

**La console reste « introuvable »** : sur le Pi, la règle udev manque
peut-être. Relancez le script d'installation. Le dialpad doit être appairé
dans les réglages Bluetooth du système et réglé sur le canal de cet
ordinateur (touche Easy-Switch). Sous Windows et macOS, un avis indique sinon
que Logi Options+ tourne (section 9.5.1).

**Le dialpad ne s'ouvre pas sur le Mac** : en Bluetooth, le dialpad se
présente aussi comme une souris. macOS ne livre ces appareils qu'avec
l'autorisation *Surveillance de l'entrée*. StyXmtr la demande au premier
essai. Activez StyXmtr dans *Réglages Système > Confidentialité et sécurité >
Surveillance de l'entrée* et redémarrez StyXmtr. Après chaque mise à jour,
macOS redemande. Le keypad sur câble USB n'en a pas besoin.

**Le keypad affiche des images de Logi Options+** : Options+ tourne alors
encore et peint par-dessus les images de StyXmtr. Arrêtez-le avec le bouton de
la page *Console*.

**Coupures du son ou trous dans le signal émis** : la barre d'état compte les
blocs perdus et les coupures. Si les chiffres augmentent, reliez l'ordinateur
et le Pluto au réseau par câble plutôt qu'en Wi-Fi. Si la barre du bas
affiche *Le Pluto ne fournit que …* ou *Émission : le Pluto ne reçoit que …*,
la liaison ne suit pas la fréquence d'échantillonnage (chapitre 10, fréquence
d'échantillonnage).

Vous pouvez aussi vérifier le chemin vers le Pluto sans StyXmtr. Trois
choses trahissent le plus souvent un adaptateur réseau inadapté :

- **Vitesse de la liaison.** Beaucoup d'adaptateurs réseau USB ne se
  connectent qu'à 100 Mbit/s. Au quotidien, on ne le remarque pas. StyXmtr
  transfère 4 octets par échantillon
  dans chaque sens. À 0,768 MS/s, cela fait environ 3,1 Mo/s (25 Mbit/s), à
  1,344 MS/s environ 5,4 Mo/s (43 Mbit/s), à 2,304 MS/s environ 9,2 Mo/s
  (74 Mbit/s) et à 3,072 MS/s environ 12,3 Mo/s (98 Mbit/s). Autant part
  vers le Pluto et autant revient, plus un peu pour le protocole réseau.
  Le câble transporte les deux sens séparément, les 100 Mbit/s valent donc
  pour chaque sens. Sur le papier, cela suffit jusqu'à 2,304 MS/s, mais pas
  pour 3,072 MS/s. Sous Windows, PowerShell affiche la vitesse de chaque adaptateur :

  ```
  Get-NetAdapter | Format-Table Name, InterfaceDescription, LinkSpeed
  ```

  Sous Linux et sur le Pi, `ethtool eth0` (adaptez le nom de l'adaptateur)
  affiche la ligne `Speed` ; sur le Mac, voyez *Réglages Système > Réseau >
  Détails > Matériel*.

- **Temps de réponse irrégulier.** Un ping d'une minute montre si les
  paquets arrivent régulièrement. Indiquez l'adresse de votre Pluto :

  ```
  ping -n 60 -l 1400 192.168.2.1
  ```

  Sur le Mac et sous Linux, c'est `ping -c 60 -s 1400 192.168.2.1`. Par
  câble, les temps restent en général sous 2 ms. Des pointes isolées
  au-delà de 20 ms ou des paquets perdus collent avec des coupures chaque
  seconde. En Wi-Fi, de telles pointes sont normales ; c'est pourquoi le
  Pluto se branche par câble.

- **Économie d'énergie de l'adaptateur.** Dans les propriétés de
  l'adaptateur (Windows : *Gestionnaire de périphériques > Cartes réseau >
  Propriétés > Avancé*), désactivez *Energy Efficient Ethernet* ou *Green
  Ethernet*. Sous *Gestion de l'alimentation*, décochez « Autoriser
  l'ordinateur à éteindre ce périphérique ». Sous Windows, la suspension
  sélective USB des options d'alimentation en fait aussi partie. Ces
  fonctions endorment l'adaptateur pendant de courtes pauses, et le réveil
  coûte exactement les millisecondes qui manquent au flux d'émission.

Si rien de tout cela n'aide, choisissez une fréquence d'échantillonnage plus
basse. À 0,768 MS/s, StyXmtr s'en sort même avec une liaison lente.


## 15. Envoyer un rapport d'erreur

Si rien dans le chapitre 14 n'aide, écrivez un e-mail à l'auteur. Pour qu'il
trouve vite la panne, StyXmtr prépare tout ce qu'il faut sous forme de texte.

Ouvrez *Paramètres > Rapport d'erreur*. StyXmtr assemble le rapport en
quelques secondes : système et affichage, connexion et Pluto, son, MIDI,
interfaces, la configuration, vos réglages et les 300 dernières lignes du
journal. *Copier dans le presse-papiers* le reprend, et vous le collez dans
l'e-mail. Ajoutez en quelques phrases ce que vous avez fait et ce qui s'est
passé ensuite. Si vous préférez joindre un fichier, *Enregistrer dans un
fichier* dépose le rapport sous le nom `StyXmtr-Diagnose.txt` dans le dossier
`StyXmtr` de votre dossier personnel.

Sous *Système*, le rapport indique aussi sur quel ordinateur tourne
StyXmtr : processeur, cœurs de CPU et threads, mémoire et, sous Windows, le mode
d'alimentation. Il ajoute la part de l'ordinateur prise par StyXmtr : sur la
dernière minute, comme valeur la plus haute en 5 secondes des 10 dernières
minutes, et depuis le démarrage. Les pourcentages comptent comme dans le
Gestionnaire des tâches, rapportés à tout l'ordinateur. À côté figure la charge
de tous les programmes ensemble. Si le son hache ou si StyXmtr signale que le
Pluto livre trop peu, cela montre si l'ordinateur ne suit pas. Le pic reste
visible même si vous êtes déjà revenu en réception après l'émission.

Les clés, jetons et mots de passe ne figurent pas dans le rapport. Votre
indicatif et l'adresse du Pluto y figurent, car sans eux une panne de
connexion est difficile à suivre. Vous voyez tout le texte avant de l'envoyer.

**Si StyXmtr ne démarre pas du tout**, vous n'arrivez pas aux paramètres. Il
existe pour cela un second chemin :

- Windows : *StyXmtr Rapport d'erreur* dans le menu Démarrer
- Raspberry Pi : *StyXmtr Fehlerbericht* dans le menu, sous Hamradio
- Mac : dans le Terminal, `/Applications/StyXmtr.app/Contents/MacOS/StyXmtr --diagnose`

Cela écrit le même rapport, sans interface, dans le fichier
`StyXmtr-Diagnose.txt` et l'ouvre dans l'éditeur de texte. StyXmtr regarde
aussi ce qui est branché en USB et interroge la dernière adresse du Pluto
utilisée.

StyXmtr écrit aussi son journal dans le fichier `StyXmtr.log`, dans le même
dossier. Au-delà de 1 Mo, il est mis de côté sous le nom `StyXmtr.log.1`.

## 16. Annexe : le procédé QTOC

QTOC est documenté ouvertement. Avec les indications de ce chapitre, vous pouvez
construire votre propre émetteur et récepteur QTOC qui fonctionne avec StyXmtr.
Les valeurs proviennent du code source (`src/dsp/pskcal.cpp`). Un test recalcule
les valeurs de contrôle de la fin à chaque compilation.

QTOC est libre. Chacun peut le reproduire sans demander, y compris dans ses
propres programmes. Le code source de StyXmtr est public sur
github.com/DL1EGL/StyXmtr. À côté de `src/dsp/pskcal.cpp`, vous y trouverez un
petit programme de référence en Python, `tools/qtoc_reference.py` (section
16.8).

### 16.1 Vue d'ensemble

| Grandeur | Valeur |
|---|---|
| Modulation | BPSK, étalement par séquence directe, un passage du code par symbole |
| Débit de chips | 1000 chips/s (durée de chip Tc = 1 ms) |
| Code d'étalement | séquence m, 31 chips |
| Durée de symbole (période) | 31 ms, environ 32,26 symboles/s |
| Forme d'impulsion | racine de cosinus surélevé, roll-off 0,5, ±4 chips |
| Sous-porteuse | 1500 Hz dans le signal audio |
| Bande occupée | 1500 Hz, de 750 à 2250 Hz au-dessus de la fréquence d'émission (USB) |
| Trame | 141 périodes = 4371 chips, avec montée et descente du filtre 4379 chips = 4,379 s |
| Un passage | une trame ; ensuite l'émetteur reste passé en émission 1 s sans signal |

StyXmtr émet le signal audio en USB-D, donc sans égaliseur ni compresseur,
sur la fréquence réglée dans la partie SSB de QO-100 ou dans la plage des modes
numériques (montée de 2400,080 à 2400,150 MHz, jusqu'à 2700 Hz de largeur de
bande). En LSB-D il se trouve en miroir en dessous. Un récepteur n'a rien à
savoir du niveau ni de la phase de la porteuse ; le procédé est conçu pour cela.

### 16.2 Le code d'étalement

Le code est la séquence m du polynôme x⁵ + x³ + 1, produite par un registre à
décalage de 5 bits qui démarre avec des uns partout. Chaque pas sort le bit de
poids faible. Un 1 devient le chip −1, un 0 le chip +1 :

```
state = 0b11111                       # 5 bits
for i in 0..30:
    bit     = state & 1
    chip[i] = -1 if bit else +1
    fb      = (state ^ (state >> 3)) & 1
    state   = (state >> 1) | (fb << 4)
```

Cela donne (+ pour +1, − pour −1) `-----++--+-++-++++-+-+---+--+++`.
L'autocorrélation cyclique vaut 31 pour un décalage nul et −1 partout ailleurs.
Chaque période de la trame commence par le chip 0.

### 16.3 La trame

Chaque période k porte un signe s[k], +1 ou −1. Les 31 chips de la période sont
multipliés par ce signe. La trame a trois parties :

| Périodes | Partie | Signe |
|---|---|---|
| 0 à 47 | préambule | tous +1 |
| 48 à 60 | synchro | s[k] = s[k−1] · d, avec d tiré du Barker 13 inversé : − − − − − + + − − + − + − |
| 61 à 140 | charge utile, 80 bits | s[k] = s[k−1] · (bit 1 donne −1, bit 0 donne +1) |

La synchro et la charge utile sont donc codées de façon différentielle : un
1 inverse le signe, un 0 le garde. Une phase de porteuse inconnue ne gêne donc
pas. Le préambule se termine par +1, les périodes de synchro 48 à 60 portent
donc `-+-+---+--++-`. Le premier bit de la charge utile se rapporte à la
dernière période de synchro (−1).

### 16.4 La charge utile

Les 80 bits partent bit de poids fort en premier :

| Bits | Contenu |
|---|---|
| 0 à 59 | indicatif, 10 caractères de 6 bits |
| 60 à 63 | numéro de passe 0 à 15 |
| 64 à 79 | CRC-16/CCITT-FALSE sur les bits 0 à 63 |

L'alphabet : 0 est l'espace et complète les indicatifs courts, 1 à 26 sont A à
Z, 27 à 36 les chiffres 0 à 9, 37 est « / » et 38 est « - ». Les valeurs 39 à
63 n'apparaissent pas ; le récepteur rejette alors la trame. Avant l'émission,
l'indicatif passe en majuscules, tous les autres caractères disparaissent et il
s'arrête à 10 caractères. À la lecture, les espaces de fin sont supprimés.

Le numéro de passe distingue les passes successives d'une même station. StyXmtr
l'incrémente à chaque passe ; après 15 vient 0.

Pour la somme de contrôle, les bits 0 à 63 sont regroupés en 8 octets, bit de
poids fort en premier. CRC-16/CCITT-FALSE signifie : polynôme 0x1021, valeur
initiale 0xFFFF, pas d'inversion des bits, pas de XOR final. Les 16 bits suivent
eux aussi poids fort en premier.

Un exemple : « DL1EGL » donne les valeurs de caractère 4, 12, 28, 5, 7, 12 et
quatre fois 0 pour le remplissage. Avec le numéro de passage 3 et la somme de
contrôle, ce sont les 80 bits de 16.7.

### 16.5 La forme d'onde

Chaque chip est mis en forme par une impulsion en racine de cosinus surélevé
(roll-off 0,5), tronquée à ±4 chips et ramenée à une crête de 1. Le chip 0 de la
première période se trouve 4 chips après le premier échantillon. Le signal en
bande de base x(t) est multiplié par un cosinus de 1500 Hz dont la phase vaut
0 au premier échantillon :

```
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(t) otherwise  = (sin(pi t (1-b)) + 4 b t cos(pi t (1+b))) / (pi t (1 - (4 b t)^2))
p(t)            = h(t) / h(0)  for |t| <= 4,  else 0        (t in chips, b = 0.5)

x(t)  = sum over i = 0..4370 of  s[i div 31] * chip[i mod 31] * p(t/Tc - 4 - i)
a(t)  = x(t) * cos(2 pi * 1500 Hz * t)                     (Tc = 1 ms, t = 0 at sample 0)
```

Pour finir, StyXmtr ramène le résultat à une crête de 1. La fréquence
d'échantillonnage est libre. Tune-PWR fixe le niveau d'émission.

### 16.6 Recevoir

Le fonctionnement d'un récepteur est libre. Voici comment fait StyXmtr, et c'est
facile à reproduire :

1. Ramener la réception (sur QO-100 après la correction par la balise) de la
   fréquence d'émission plus 1500 Hz à 0 Hz et décimer à environ 4 kHz. Une
   période compte alors 124 échantillons.
2. Recherche grossière : corréler cycliquement des blocs de 31 ms avec le code
   (par FFT), pour des hypothèses de fréquence espacées de 16 Hz. Les modules
   additionnés sur 48 blocs donnent la phase du code et la fréquence.
3. Désétaler période par période à cette phase du code. On obtient une valeur
   complexe z[k] par période.
4. Décider de façon différentielle : Re(z[k] · conj(z[k−1])) < 0 signifie bit 1.
   Le préambule et le mot de synchro fixent le début de la trame.
5. Fréquence fine : le préambule désétalé est une porteuse pure. Sa rotation
   d'une période à l'autre donne la fréquence à une fraction de hertz près.
6. Lire les 80 bits de charge utile et vérifier la somme de contrôle.

QTOC cherche son propre écho sur ±5 kHz, QTOC-Decode les trames d'autres
stations sur ±3 kHz. Comme le signal est étalé, il apparaît dans la cascade
environ 17 dB plus bas qu'une porteuse de même puissance. La corrélation sur
toute la trame récupère cette énergie.

Les étapes 4 et 5 peuvent aussi s'inverser. Le carré de z[k] · conj(z[k−1]) ne
dépend plus des données et donne la rotation avant toute décision. C'est ce que
fait le programme de référence. Cela compte, car un reste de 8 Hz fait déjà
tourner la phase de 90° d'une période à la suivante.

Au lieu de données I/Q, le signal BF d'un récepteur SSB ordinaire en USB
convient aussi. La trame se trouve alors à 1500 Hz dans la bande BF, et l'étape
1 ramène ces 1500 Hz à 0 Hz. Pour la fréquence d'émission de l'autre station,
retranchez 1500 Hz du centre du signal ; en LSB, ajoutez 1500 Hz. C'est ainsi
que QTOC-Decode place son repère sur le VFO de l'autre station.

### 16.7 Valeurs de contrôle

Ces valeurs permettent de vérifier votre propre encodeur :

```
code (31 chips)                -----++--+-++-++++-+-+---+--+++
sync, period signs 48..60      -+-+---+--++-
CRC-16/CCITT-FALSE("123456789") 0x29B1
payload "DL1EGL", run 3        10C7051CC00000032C6C
  as bytes                     10 C7 05 1C C0 00 00 03 | CRC 2C 6C
audio "DL1EGL", run 3, 8000 Hz 35032 samples, sum of squares 8505.0258
  samples 4000..4005           -0.778686 -0.327081 0.617219 0.787136 0.000000 -0.696550
```

Les échantillons sont ceux du signal BF après normalisation à une crête de 1
(section 16.5). Ils vérifient d'un coup la forme d'impulsion, le calage temporel
et la sous-porteuse.

### 16.8 Le programme de référence

`tools/qtoc_reference.py` est un petit encodeur et décodeur en Python qui n'a
besoin que de numpy. Nous l'avons écrit uniquement à partir de ce chapitre, sans
aucune partie de StyXmtr. Il produit échantillon par échantillon le même signal
que StyXmtr, et un test le vérifie à chaque compilation.

```
python qtoc_reference.py encode DL1EGL 3 qtoc.wav --rate 48000
python qtoc_reference.py decode enregistrement.wav
python qtoc_reference.py selftest
```

`encode` écrit une trame dans un fichier WAV. Injectée dans un émetteur SSB en
USB, c'est une trame QTOC sur la fréquence réglée. N'émettez que dans les plages
de 16.1.

`decode` lit le signal BF d'un récepteur SSB en USB : un fichier WAV mono à
n'importe quelle fréquence d'échantillonnage, d'au moins 4,6 s et contenant la
trame entière. Il affiche l'indicatif, le numéro de passage, le début de la
trame et l'écart de la sous-porteuse par rapport à 1500 Hz. Il cherche sur ±600
Hz (`--search` le change) et lit les trames à partir d'environ 25 dB-Hz de C/N0.

`selftest` vérifie les valeurs de 16.7 et lit une trame bruitée.

## 17. Annexe : l'ALT-Modem

L'ALT-Modem (Adaptive LDPC Transfer, section 7.9) est documenté ouvertement. Avec
les indications de ce chapitre, vous pouvez construire votre propre émetteur et
récepteur qui fonctionne avec StyXmtr. Les valeurs proviennent du code source
(`src/dsp/datalink*.cpp`, pour le format d'image `src/app/strip_picture.cpp`, pour
la réponse automatique `src/app/file_modem.cpp`). Un test recalcule les valeurs de
contrôle de 17.9 à chaque compilation.

Le procédé est libre. Chacun peut le reproduire sans demander, y compris dans ses
propres programmes. Rien n'est chiffré, et chaque bloc porte l'indicatif de
l'émetteur. Le code source de StyXmtr est public sur github.com/DL1EGL/StyXmtr. Vous y
trouverez aussi un petit programme de référence en Python,
`tools/alt_modem_reference.py` (section 17.10).

### 17.1 Vue d'ensemble

| Grandeur | Valeur |
|---|---|
| Modulation | une porteuse, BPSK, QPSK, 8PSK ou 16APSK |
| Débit de symboles | 2100 symboles/s |
| Forme d'impulsion | racine de cosinus surélevé, roll-off 0,2, ±12 symboles |
| Centre dans le signal BF | 1550 Hz |
| Bande occupée | 2520 Hz, de 290 à 2810 Hz au-dessus de la fréquence d'émission (USB) |
| Protection contre les erreurs | LDPC de rendement 1/2, 2/3 ou 3/4, mot de code de 16200 ou 3240 bits |
| Transmission | une suite de blocs sans pause, de 0,50 à 8,65 s par bloc |

StyXmtr émet le signal BF en USB-D, donc sans égaliseur ni compresseur. En LSB-D, il
est inversé, et l'autre station doit alors régler LSB elle aussi. Un récepteur n'a
besoin de connaître ni l'amplitude, ni le niveau choisi, ni la phase de la porteuse :
tout est dans le signal.

Voici comment naît une transmission : le nom du fichier et le fichier forment une
suite d'octets, le **transfert** (17.2). L'émetteur la découpe en morceaux et place
chacun dans un bloc (17.3). Les bits du bloc sont embrouillés, protégés contre les
erreurs et réordonnés (17.4, 17.5). Ils deviennent des symboles, auxquels s'ajoutent
des symboles connus pour le récepteur (17.6), et le résultat est le signal BF (17.7).

Dans tout ce chapitre, les nombres de plusieurs octets commencent par l'octet de poids
fort, et les octets par le bit de poids fort. CRC-32 est la somme de contrôle
qu'utilisent aussi ZIP et PNG (polynôme 0x04C11DB7, réfléchi, valeur initiale et XOR
final 0xFFFFFFFF).

Des nombres aléatoires fixes servent à plusieurs endroits. Ils viennent d'un petit
générateur (xorshift32) qui part d'une graine (seed) différente pour chaque usage :

```
next():                                  # 32-bit unsigned, state = seed at first
    state ^= state << 13
    state ^= state >> 17
    state ^= state << 5
    return state
```

### 17.2 Le transfert

| Octets | Contenu |
|---|---|
| 1 | longueur L du nom de fichier, de 0 à 80 |
| L | nom de fichier en ASCII imprimable (0x20 à 0x7E). StyXmtr remplace les autres caractères par « _ » et raccourcit les noms trop longs avant l'extension |
| reste | le fichier, inchangé |

Le transfert a un **identifiant** : le CRC-32 de tous ses octets. Le même fichier avec
le même nom a donc toujours le même identifiant. Toutes les positions de ce chapitre
comptent à partir de l'octet de longueur, qui a la position 0.

StyXmtr accepte les fichiers jusqu'à 4 Mio (4194304 octets) et refuse les fichiers
vides. Il conserve les images (JPEG, JPEG 2000, PNG, GIF, BMP, AVIF et le format de
17.11) et les extensions `.txt`, `.adi`, `.csv`, `.gpx` et `.pdf`. Il rejette tout le
reste. Il réduit le plus souvent ses propres images et les émet dans le format de 17.11.
Un fichier JPEG ou JPEG 2000 déjà plus petit part tel quel.

Un **message** est un fichier ordinaire avec l'extension `.txt`. StyXmtr émet au
plus 200 caractères et affiche comme messages les fichiers texte jusqu'à 1000
octets. Le texte est en UTF-8 ou en Windows-1252 : ce qui n'est pas de l'UTF-8
valide, StyXmtr le lit en Windows-1252. Le nom est libre. StyXmtr prend la date et
l'heure UTC et un tiret, par exemple `261227143000-.txt`.

### 17.3 Le bloc

Chaque bloc se suffit à lui-même. Il dit à quel transfert il appartient et où vont ses
octets. Les blocs peuvent donc arriver dans n'importe quel ordre, arriver deux fois ou
être renvoyés plus tard à un autre niveau.

La charge utile d'un bloc :

| Octets | Contenu |
|---|---|
| 1 | format : 0x10 pour un morceau, 0x11 pour un bloc de réserve (voir plus bas). Rejeter les autres valeurs |
| 4 | identifiant du transfert |
| 3 | longueur de tout le transfert en octets |
| 3 | position de ce morceau |
| 2 | longueur de ce morceau, au moins 1 |
| 9 | indicatif, 12 caractères de 6 bits chacun |
| … | le morceau, puis des octets nuls jusqu'à la taille fixe |
| 4 | CRC-32 de tout ce qui précède, octets nuls compris |

Dans l'indicatif, 0 veut dire « aucun caractère », y met fin et complète le reste. 1 à
26 sont A à Z, 27 à 36 les chiffres 0 à 9, 37 est « / ». 38 à 63 n'apparaissent pas,
StyXmtr les ignore. « DL1EGL » donne 4, 12, 28, 5, 7, 12 et six fois 0.

La place disponible dépend du niveau et de la longueur du bloc. n est le nombre de
bits du mot de code, k le nombre de bits de données qu'il contient. **Morceau** est la
longueur maximale du morceau, donc la charge utile moins 26 :

| Numéro de mode | Mode | n | k | Charge utile, octets | Morceau, octets | Symboles | Durée |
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

La charge utile devient des bits et remplit les premiers des k bits de données. Les
bits qui restent à la fin, parce que k n'est pas un multiple de 8, valent 0.

Le choix des blocs est libre. StyXmtr émet des blocs longs au niveau choisi. Le reste
part en blocs courts, un mode plus haut dans le tableau (après QPSK 3/4, donc, QPSK
1/2 ; BPSK 1/2 ne change pas), si ensemble ils ont moins de symboles qu'un bloc long.

Les **blocs de réserve** sont facultatifs. Chacun remplace n'importe quel bloc perdu.
Imaginez une somme de contrôle qui permet de recalculer un morceau manquant : avec deux
blocs de réserve, ce sont deux morceaux, peu importe lesquels. Un émetteur peut les
omettre, et un récepteur simple peut les ignorer. Ils sont construits comme ci-dessus, à
ces différences près : le format est 0x11. À la place de la position figure le numéro r du
bloc de réserve, à partir de 0. La longueur est S, et à la place du morceau suivent S
octets calculés à partir de tout le transfert (code de Cauchy) :

```
K = ceil(total / S),   piece i = bytes i*S .. i*S + S-1 of the transfer, then zeros
spare block r = 0, 1, ...:
    byte j = sum over i = 0 .. K-1 of  (piece i)[j] * inverse((255 - r) XOR i)
GF(256), polynomial 0x11D:  a + b = a XOR b,   2 * a = a << 1, XOR 0x11D if above 255
K + number of spare blocks <= 256
```

S est libre tant qu'il tient dans le bloc. StyXmtr prend le plus grand morceau du niveau
d'après le tableau et ajoute les blocs de réserve à la fin, comme blocs longs du même
niveau. Avec 10 ou 20 %, il émet cette part de K, arrondie. À partir de K = 256, et quand
il renvoie des parties, il n'en émet aucun.

### 17.4 Embrouillage et protection contre les erreurs

D'abord, les k bits de données sont **embrouillés** : chaque bit est combiné par XOR
avec le bit de poids fort du nombre aléatoire suivant, graine 5, en repartant du début
à chaque bloc. Les bits nuls qui restent à la fin sont embrouillés aussi.

Vient ensuite le **code LDPC**. Il ajoute m = n − k bits de parité aux k bits de
données. Les bits de données sont répartis en groupes de Z bits. Pour chaque groupe,
le tableau de 17.5 donne une suite de nombres t :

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

Pour le récepteur, cela signifie : le contrôle i couvre tous les bits de données qui
agissent sur sum[i], plus parity[i] et, sauf pour i = 0, parity[i−1]. Ensemble, ils
donnent toujours 0.

Pour finir, les n bits sont **réordonnés**, afin qu'une brève perturbation ne touche
que légèrement de nombreux endroits du mot de code :

```
place = [0, 1, ..., n-1],   seed 4
for i = n-1 down to 1:
    j = next() mod (i + 1)
    swap place[i], place[j]
sent[place[i]] = codeword[i]                          # i = 0 .. n-1
```

### 17.5 Les tableaux des six codes

Chaque groupe est une suite de nombres. Les premiers groupes ont chacun leur ligne,
puis viennent des groupes de trois nombres, séparés par « | ». Les parenthèses
indiquent combien de groupes ont quelle longueur. Les groupes se comptent de gauche à
droite et de haut en bas.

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

### 17.6 Les symboles d'un bloc

| Symboles | Partie |
|---|---|
| 96 | préambule : symboles QPSK connus, graine 4024 |
| 64 | numéro de mode, BPSK |
| puis 90 et 10 en alternance | 90 symboles de données, 10 pilotes, jusqu'à l'émission des n bits |

Chaque bloc se termine par 10 pilotes. Le suivant commence aussitôt, sans pause.

**Correspondance des bits.** Chaque symbole prend 1, 2, 3 ou 4 bits de `sent`, le
premier étant celui de poids fort. Les angles sont en degrés, le module vaut 1, sauf
en 16APSK :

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

**Le préambule et les pilotes** sont des symboles QPSK. Leur valeur de 0 à 3 est
donnée par les deux bits de poids fort du nombre aléatoire suivant. Les pilotes ont la
graine 3 et continuent à travers tout le bloc : les 10 premières valeurs pour le
premier groupe, les 10 suivantes pour le deuxième. Chaque bloc repart du début.

**Le numéro de mode** m figure dans le tableau de 17.3. Il est émis comme l'une de
douze séquences de Walsh. Ce sont des séquences de 64 signes qui, deux à deux,
diffèrent exactement à la moitié des places, et qu'on distingue donc même avec un
signal faible :

```
for i = 0 .. 63:                                      # seed 2, m = mode number
    r      = next() >> 31
    w      = (number of ones in (m AND i)) mod 2
    out[i] = -1 if r != w else +1
```

### 17.7 La forme du signal

Les symboles de tous les blocs forment une seule suite de N symboles. Chacun reçoit la
forme d'une impulsion en racine de cosinus surélevé, et l'ensemble est décalé à 1550
Hz :

```
T = 1 / 2100 s,   b = 0.2
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(u) otherwise  = (sin(pi u (1-b)) + 4 b u cos(pi u (1+b))) / (pi u (1 - (4 b u)^2))
h(u)            = 0  for u < -12 and for u >= 12      (u in symbols)

x(t) = sum over i = 0 .. N-1 of  symbol[i] * h(t/T - 12 - i)
a(t) = Re( x(t) * exp(j 2 pi * 1550 Hz * t) ) / max |x|       (t = 0 at sample 0)
```

La suite dure (N + 24) / 2100 secondes, arrondies vers le bas à des échantillons
entiers. StyXmtr émet 0,4 s de silence avant, pour que l'émetteur soit bien activé, et
0,2 s après. La fréquence d'échantillonnage est libre, StyXmtr prend 16000 Hz. « max
|x| » est la crête la plus haute de l'enveloppe, mesurée sur ces échantillons. StyXmtr
module jusqu'à 0,891 de cette valeur (−1 dBFS). N'écrêtez pas le signal : cela coûte
de la marge, surtout en 16APSK.

### 17.8 Recevoir

Le fonctionnement d'un récepteur est libre. Voici comment procède StyXmtr, et c'est
facile à reproduire :

1. Mélanger le signal BF de 1550 Hz vers 0 Hz et le filtrer avec la même impulsion en
   racine de cosinus surélevé. Quatre échantillons par symbole suffisent.
2. Chercher le préambule : comparer à chaque endroit avec les 96 symboles connus. Pour
   qu'un écart de fréquence ne gêne pas, StyXmtr additionne les symboles par 8, puis
   essaie des écarts jusqu'à ±64 Hz par pas de 8 Hz. Ce qui compte est la part de
   l'énergie qui correspond au préambule. Pour qu'un écart plus grand ne gêne pas non
   plus, il cherche dans cinq bandes côte à côte, décalées de 0, ±128 et ±256 Hz. Chacune
   demande son propre filtre, car si l'écart est trop grand, le filtre entame le signal.
3. Lire le numéro de mode : essayer les douze séquences. Avec le préambule, elles
   donnent aussi l'écart à 1 Hz près. La longueur du bloc est maintenant connue.
4. Quand le bloc est complet, déterminer l'horloge, la fréquence exacte et sa dérive à
   partir du préambule, du numéro de mode et des pilotes. L'horloge compte : si les
   cartes son diffèrent de 50 ppm, cela fait déjà 0,9 symbole à la fin du bloc le plus
   long. StyXmtr compense jusqu'à 60 ppm.
5. Estimer en continu la phase de la porteuse d'après les symboles connus et la
   compenser.
6. Calculer pour chaque symbole de données une probabilité par bit, rétablir l'ordre
   et décoder le code LDPC de façon itérative (belief propagation).
7. Si cela n'aboutit pas, les bits provisoires aident : ils permettent de mieux
   estimer la phase et de décoder encore une fois. StyXmtr le fait jusqu'à quatre
   fois.
8. Annuler l'embrouillage, vérifier CRC-32 et format, écrire le morceau à sa position.
9. S'il y a au moins autant de blocs de réserve de même S que de morceaux (de S octets
   chacun) où il manque quelque chose, ceux-ci se calculent : retirer de chaque bloc de
   réserve les morceaux connus, puis résoudre le système d'équations linéaires dans
   GF(256). Il a toujours exactement une solution.

Quand tous les octets d'un transfert sont là, leur CRC-32 doit donner l'identifiant.
Sinon, rejetez-le. Plusieurs transferts peuvent alterner, StyXmtr garde les huit
derniers. Ne vous fiez à aucun nombre du bloc avant de l'avoir vérifié : la longueur
du morceau doit tenir dans le bloc, la position plus la longueur dans le transfert
(pour un bloc de réserve : K + r au plus 255), et celui-ci ne doit pas dépasser 4 Mio plus le nom. Le nom de fichier peut être dangereux
lui aussi, par exemple s'il contient un chemin.

Pour StyXmtr, les deux stations ensemble peuvent être au plus à environ 320 Hz de la
fréquence, et celle-ci peut dériver jusqu'à 1,5 Hz par seconde. Le tableau suivant
donne le rapport S/N nécessaire dans 3 kHz de bande. À ces valeurs, 1500 blocs sur
1500 sont arrivés en simulation, avec un bruit blanc, jusqu'à ±30 Hz d'écart, ±0,5
Hz/s de dérive et ±20 ppm d'erreur d'horloge :

| BPSK 1/2 | QPSK 1/2 | QPSK 3/4 | 8PSK 2/3 | 16APSK 2/3 | 16APSK 3/4 |
|---|---|---|---|---|---|
| −2,8 dB | 0,3 dB | 3,4 dB | 6,0 dB | 8,3 dB | 10,0 dB |

**Demander ce qui manque.** Une demande est un transfert ordinaire avec le nom de
fichier `req.alt`. L'indicatif du bloc dit qui demande. Le fichier contient :

| Octets | Contenu |
|---|---|
| 1 | format, toujours 0x01 |
| 4 | identifiant du transfert concerné |
| 3 | sa longueur en octets |
| 3 + 3 chacune | position et longueur de chaque partie manquante |

Il y a de 1 à 100 parties, en ordre croissant, avec un intervalle entre elles. S'il y
a plus de trous, la dernière partie va jusqu'à la fin du dernier trou. StyXmtr émet
les demandes en QPSK 1/2, ou en BPSK 1/2 si l'image est arrivée ainsi. La règle de
17.3 vaut pour les blocs, les demandes courtes partent donc en bloc court en BPSK 1/2.
Celui qui a émis le fichier renvoie ces octets dans de nouveaux blocs avec le même
identifiant, à n'importe quel niveau. StyXmtr prend un niveau plus robuste qu'avant.

**Demander et renvoyer automatiquement.** Les deux sont facultatifs. Dans StyXmtr,
l'opérateur les active avec **REQ Auto** et **REQ Ack Auto**. Si votre programme le
fait aussi, gardez de préférence les mêmes temps, pour que les stations n'émettent
pas les unes sur les autres :

* **Demander :** après la fin de l'émission, attendre 4 s plus un temps aléatoire de
  3 s au plus. Si une émission commence entre-temps, attendre de nouveau après elle.
  Deux demandes au plus partent par transfert. Si la première n'a rien apporté de
  nouveau, la seconde suit au plus tôt 15 s après la fin de la première, plus la
  même attente qu'avant celle-ci. Les 15 s repartent de zéro après chaque signal d'une
  autre station. S'il manque des parties de plusieurs transferts, StyXmtr les demande à
  tour de rôle, chacun avec sa propre demande et avec les mêmes attentes entre elles.
* **Renvoyer :** attendre qu'aucun signal de l'ALT-Modem n'ait été entendu pendant
  9 s. C'est plus long que l'attente avant une demande. Ainsi, toutes les stations
  peuvent demander, et un seul renvoi avec toutes les parties voulues suffit à
  toutes. StyXmtr renvoie automatiquement trois fois au plus par transfert.
* **Seulement la station concernée :** StyXmtr garde ses huit derniers transferts.
  S'il ne connaît pas l'identifiant ou si une partie se trouve hors du fichier, il
  se tait. S'il manque quelque chose à une demande, personne ne le redemande.
* **Même fréquence :** StyXmtr ne répond que si la fréquence réglée est à 100 Hz au
  plus de celle du transfert.

Par un satellite, on s'entend soi-même. StyXmtr ignore donc tout ce qui arrive
pendant sa propre émission et jusqu'à 1 s après. Ce n'est que dans l'autotest qu'il
traite sa propre émission comme celle d'une autre station. Pour votre programme
aussi, c'est un bon moyen de vérifier la demande et le renvoi sans seconde station.

### 17.9 Valeurs de contrôle

Ces valeurs permettent de vérifier votre propre émetteur pas à pas :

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

Les échantillons sont ceux de la suite seule, sans le silence avant et après, calculés
avec max |x| = 1 (17.7). Ils vérifient d'un coup la forme d'impulsion, le calage
temporel et la porteuse.

### 17.10 Le programme de référence

`tools/alt_modem_reference.py` est un petit encodeur et décodeur en Python qui n'a
besoin que de numpy. Il est écrit uniquement à partir de ce chapitre, sans aucune
partie de StyXmtr. Nous l'avons vérifié avec StyXmtr dans les deux sens.

```
python alt_modem_reference.py encode photo.jp2 DL1EGL 1 alt.wav --rate 48000
python alt_modem_reference.py encode photo.jp2 DL1EGL 1 alt.wav --reserve 10
python alt_modem_reference.py decode enregistrement.wav --out dossier
python alt_modem_reference.py request enregistrement.wav DL2XYZ request.wav
python alt_modem_reference.py encode photo.jp2 DL1EGL 0 again.wav --parts 1404..4211,20500..20999
python alt_modem_reference.py pack photo.jpg photo.sxp --quality 50
python alt_modem_reference.py unpack photo.sxp photo.png
python alt_modem_reference.py selftest
```

`encode` écrit une transmission dans un fichier WAV : fichier, indicatif, niveau de 0
(BPSK 1/2) à 5 (16APSK 3/4). Injectée dans un émetteur SSB en USB, c'est une
transmission de l'ALT-Modem sur la fréquence réglée. Sans `--rate`, elle compte 48000
échantillons par seconde. `--reserve` ajoute des blocs de réserve, en pour cent des blocs
longs.

`decode` lit le signal BF d'un récepteur SSB en USB dans un fichier WAV mono. Il
affiche chaque bloc avec niveau, indicatif et position, et enregistre avec `--out` les
fichiers complets. Il est prévu pour des enregistrements, pas pour la réception en
direct. Nous avons lu avec les deux quatre enregistrements faits via QO-100 : en QPSK
et en 8PSK, les mêmes fichiers en sont sortis ; en 16APSK à la limite, StyXmtr a lu un
bloc de plus dans deux d'entre eux.

`request` cherche dans un enregistrement le dernier transfert incomplet et écrit la
demande correspondante, avec l'indicatif de la station qui demande. `encode` avec
`--parts` est la réponse : il n'émet de nouveau que ces octets du transfert. Les
positions figurent dans la sortie de `decode`. Le fichier et son nom doivent être
les mêmes que la première fois, sinon l'identifiant change. Le programme ne répond
pas de lui-même.

`selftest` vérifie les valeurs de 17.9 et lit une transmission bruitée à chaque
niveau, puis une autre à laquelle il manque deux blocs.

`pack` et `unpack` convertissent des images vers le format de 17.11 et inversement.
`unpack` accepte aussi un fichier qui s'arrête au milieu et montre ce que l'on voit
jusque-là. Seules ces deux commandes demandent en plus Pillow 11.3 ou plus récent, car il
contient un codec AV1.

### 17.11 Le format d'image

Pour l'ALT-Modem, une image est un fichier comme un autre ; vous pouvez donc aussi
émettre du JPEG ou du PNG. Pour ses propres images, StyXmtr utilise un format qui montre
déjà quelque chose pendant le transfert : un petit **aperçu** de toute l'image, puis
l'image nette en **bandes** horizontales. Chaque partie se lit séparément. Un trou ne
coûte donc que la bande où il se trouve.

Le nom du fichier se termine par `.sxp`, mais le format se reconnaît à ses quatre
premiers octets :

| Octets | Contenu |
|---|---|
| 4 | Marque « SXP1 » (53 58 50 31) |
| 2 | Largeur W en pixels |
| 2 | Hauteur H en pixels |
| 2 | Hauteur S d'une bande, paire et d'au moins 16 |
| 3 | Longueur de l'aperçu en octets |
| 3 chacune | Longueur de chaque bande en octets, de haut en bas |
| … | l'aperçu |
| … | les bandes, de haut en bas |

Il y a H / S bandes, arrondi au supérieur. Toutes font W pixels de large et S de haut,
la dernière prend la hauteur qui reste. L'aperçu a le quart de la largeur et de la
hauteur, arrondi aussi au supérieur. Une image peut compter au plus 8192 pixels par côté
et 16 millions de pixels en tout.

L'aperçu et les bandes sont chacun une seule image fixe en **AV1**, comme dans les
fichiers AVIF :

* 8 bits par couleur, résolution des couleurs 4:2:0. Chaque valeur de couleur se situe au
  milieu de ses quatre pixels.
* Couleurs sRGB, converties avec la matrice de BT.601, plage complète de 0 à 255. Cela
  vaut toujours, quoi que dise l'en-tête AV1.
* Chaque OBU, c'est-à-dire chaque section du flux de données AV1, indique sa longueur.
  StyXmtr omet le Temporal Delimiter du début (12 00), car il ne dit rien ici.

Le taux de compression est libre. Le récepteur n'a besoin d'aucune des valeurs
suivantes. Elles n'aident que si vos images doivent être à peu près aussi grandes
que celles de StyXmtr :

* Des bandes de 64 pixels de haut. Avec 128 pixels, on économise environ 4 % des
  données, mais l'image devient nette par pas plus grossiers. Avec 32 pixels, il en
  faut 16 à 19 % de plus.
* Encodeur libaom avec `tune=iq`, `cpu-used` 6 et un quantificateur fixe de 0 à 63 :
  60 pour *Low*, 52 pour *Normal*, 44 pour *High* et 46 pour l'aperçu.
* Au plus 0,3, 0,6 ou 1 bit par pixel pour tout le fichier. S'il est plus grand,
  StyXmtr augmente le quantificateur des bandes par pas de 3 jusqu'à ce qu'il
  convienne ou que 63 soit atteint.

Voici comment un récepteur montre l'image : dès que l'en-tête et les longueurs sont là,
il sait où se trouve chaque partie. Quand l'aperçu est complet, il l'agrandit à toute
l'image. Chaque bande complète se place par-dessus à son endroit. Ici aussi, vérifiez
chaque nombre avant de réserver de la mémoire, et rejetez les parties dont la taille ne
correspond pas à l'en-tête.

Pour vérifier, une image de 32 × 32 pixels en deux bandes, longue de 140 octets :

```
5358503100200020001000002D0000260000260A081808BF6880868342322117878786218492
493E454000903EB0D3FD8AFADE26CCE04E70A5B3EB6594A61A120A091810FFED1010D0684032
1917878786218492493E400000AEBC3B178082A6FBBDED131ED00A091810FFED1010D0684032
1917878786218492493E400000AEBC3B177CB5818CC9051594D0
```

L'aperçu commence à l'octet 19, les bandes à 64 et 102. La moitié supérieure a la couleur
RGB 200, 40, 40, la moitié inférieure 30, 60, 190. Votre résultat peut différer de 1,
selon l'arrondi.
