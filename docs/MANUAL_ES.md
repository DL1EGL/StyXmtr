# StyXmtr – Manual

*Versión 0.8.4b31 (beta), 2 de enero de 2027*

---

## 1. Qué es

**StyXmtr** convierte un ADALM-Pluto o un Pluto Plus en un transceptor.
Recibe y transmite a través del satélite QO-100 y directamente en 2 m, 70 cm,
23 cm y 13 cm. En la medida en que su Pluto cubra ese rango de frecuencias,
también puede recibir de 70 MHz a 6 GHz.

El programa funciona en Windows, en Mac con chip de Apple y en la Raspberry
Pi. El Pluto puede estar conectado al mismo ordenador o a una Pi junto a la
parábola, a la que StyXmtr accede por la red. LogRunner, el libro de guardia
del mismo autor, puede unirse a StyXmtr y compartir el equipo.

### Qué puede hacer StyXmtr

* **Recepción** en USB, LSB, CW, CW-R, AM, N-FM, los modos de datos USB-D, LSB-D, CW-D y
  CW-R-D, además de RADE V1 y V2 (voz digital de FreeDV) y radiodifusión FM (WFM,
  solo escucha).
* **Cascada grande** con plan de banda, anuncios DX y marcas de memoria,
  además de una vista de detalle alrededor del VFO y del audio.
* **Corrección por baliza en QO-100**: El LNB deriva con la temperatura.
  StyXmtr mide la baliza de forma continua y elimina la desviación, solo en
  recepción. StyXmtr no sincroniza la señal de transmisión.
* **Transmisión** con compresor, recortador, ancho de banda de transmisión,
  roger beep, VOX con anti-VOX, ecualizador de micrófono, ayuda de sintonía
  y un voice-keyer con ocho memorias.
* **Símplex en las bandas directas**: Mientras transmite en ellas, el
  receptor queda en silencio y la cascada se detiene.
* **VFO A y B**, split, RIT y XIT, teclas de memoria, Auto-VFO y Auto-RIT.
* **Medidores** de señal, relación señal/ruido, potencia de salida y
  temperaturas, además de un historial del S-meter de hasta una hora.
* **Transcription** (experimental): StyXmtr escribe lo que se dice en QO-100
  y, si lo desea, lo traduce al alemán o al inglés. Todo se calcula en su
  ordenador.
* **CW Decoder** (experimental): StyXmtr escribe como texto el CW recibido, sin
  internet y sin un segundo programa.
* **HamDRM** (experimental): transmitir y recibir imágenes digitales y archivos pequeños, como EasyPal y QSSTV.
  Las partes que falten se pueden volver a pedir.
* **ALT-Modem** (experimental): intercambiar imágenes y archivos pequeños entre dos StyXmtr, más rápido que con HamDRM o con menos señal.
* **Baliza multimedia** de AMSAT-DL: anuncios DX, boletines y archivos.
* **Salida para WSJT-X y FreeDV** con el protocolo de `rigctld` de Hamlib,
  con su propia vía de audio para los modos de datos.
* **Servidor TCI**: control y audio para WSJT-X en una sola conexión, sin cable
  virtual. Además, datos I/Q para skimmers y programas de panorama.
* **Compartir con LogRunner**: Ambos programas trabajan a la vez con el
  mismo Pluto.
* **Superficies de control**: Logitech MX Creative Console y cualquier
  controlador MIDI, con aprendizaje y plantillas listas. La consola funciona
  también sin Logi Options+, en la Raspberry Pi igual que en Windows y macOS.
* Interfaz en seis idiomas, diseño claro y oscuro.


## 2. Instalación

### 2.1 Windows

Ejecute `StyXmtr-<versión>-win64-setup.exe`. Sin más opciones, instala solo
para su cuenta y no necesita derechos de administrador. Si comparte el
ordenador con otras cuentas, elija «para todos los usuarios» en el primer
diálogo.

StyXmtr incluye la biblioteca del Pluto, libiio. Para un Pluto en la red no
necesita nada más. Si el Pluto está conectado por USB y Windows no lo
reconoce, instale el controlador USB de Analog Devices
(PlutoSDR-M2k-USB-Drivers).

El instalador pregunta al principio por su idioma. En la primera
instalación, StyXmtr adopta también ese idioma para su interfaz. Puede
cambiarlo en cualquier momento en *Ajustes > Apariencia*.

Una actualización se instala igual, y el instalador sustituye la versión
anterior. El idioma que haya elegido en StyXmtr se mantiene, siempre que
elija en el instalador el mismo idioma que la última vez. Si elige otro,
StyXmtr cambia a ese idioma. Al desinstalar se conservan sus ajustes y grabaciones, porque no
están en la carpeta del programa.

### 2.2 Mac

Necesita macOS 13.3 o posterior en un Mac con chip de Apple (M1 o más
reciente). libiio va dentro de la aplicación, no hace falta instalar nada
más.

1. Descomprima `StyXmtr-<versión>-macos-arm64.zip` y arrastre `StyXmtr.app`
   a la carpeta *Aplicaciones*.
2. Apple no ha notarizado StyXmtr. La primera vez, haga clic con el botón
   derecho en la aplicación, elija *Abrir* y confirme. Después arranca con
   normalidad.
3. macOS pide acceso al micrófono y a la red local. StyXmtr necesita ambos:
   el micrófono para transmitir, la red local para llegar al Pluto y a la Pi
   junto a la parábola. Si lo rechazó por error, vuelva a activarlo en
   *Ajustes del Sistema > Privacidad y seguridad*. Si la red local sigue sin
   funcionar, desactive StyXmtr allí, actívelo de nuevo y reinícielo.

Para transmitir, conecte el Mac a la red por cable si puede. Por wifi, el flujo
de datos hacia el Pluto tiene cortes con facilidad, y se oyen en la señal
transmitida.

### 2.3 Raspberry Pi y PC con Linux

Necesita Raspberry Pi OS de 64 bits. Descomprima el archivo y ejecute el
script de instalación:

```
tar xzf StyXmtr-<versión>-linux-arm64.tar.gz
bash StyXmtr/install.sh
```

El script descarga los paquetes necesarios (Qt 6 y libiio0), coloca el
programa en `~/Programme/StyxMTR` y lo añade al menú de inicio en *Hamradio*.
Si ya hay una versión instalada, la aparta y no la borra. Para la Logitech MX
Creative Console crea una regla de udev, para que StyXmtr pueda leer el keypad
y el dialpad sin derechos de administrador. Para ello pide una vez la
contraseña de sudo (apartado 9.5).

En un PC con Linux (x86_64) funciona igual. El archivo adecuado depende del Qt
de su sistema. Debian 13, LMDE 7, Ubuntu 26.04 y Linux Mint 23, basado en él,
traen Qt 6.8 o más reciente; ahí use `StyXmtr-<versión>-linux-x64.tar.gz`.
Linux Mint 22 y Ubuntu 24.04 solo tienen Qt 6.4. Para ellos existe
`StyXmtr-<versión>-linux-x64-qt.tar.gz`. Trae su propio Qt y por eso ocupa unos
140 MB. El script solo descarga entonces las bibliotecas del sistema que
necesita Qt. Si elige el archivo equivocado, el script le dice cuál es el
adecuado. La búsqueda de una versión nueva también se queda con el tipo que
instaló.

A partir de la versión 0.8.1b10, StyXmtr dibuja su ventana en la Pi sin el
chip gráfico, solo con el procesador. Parece al revés, pero está medido:
StyXmtr pinta la cascada y el espectro con el procesador de todos modos, y con
el chip gráfico tendría que subir cada imagen terminada una vez más. Sin el
chip gráfico, StyXmtr necesita a 0,768 MS/s más o menos medio núcleo de CPU en lugar
de casi seis décimas, con las mismas imágenes por segundo. Si aun así quiere
usar el chip gráfico, inicie StyXmtr con `QSG_RHI_BACKEND=opengl ~/Programme/StyxMTR/styxmtr`. En
Windows, macOS y los PC con Linux no cambia nada.

Si la Pi funciona sin pantalla junto al Pluto en la parábola, basta con el
servicio:

```
bash StyXmtr/install.sh --service-only
```

Entonces `styxmtr-service` arranca cada vez que se enciende la Pi y espera en
el puerto 52100 a StyXmtr o LogRunner en el PC. El script muestra al final la
clave para la conexión. También está en
`~/StyXmtr/PlutoService/schluessel.txt`.

El servicio crea la clave él mismo en su primer arranque, una secuencia
aleatoria de 32 caracteres. Así que en la Pi no hay que introducir nada. Solo
la necesita en el PC: en StyXmtr en *Ajustes > Radio > Pluto a
través de StyXmtr-Bridge* (apartado 3.1), en LogRunner en sus ajustes de
conexión. Ambos la recuerdan, así que la introduce una sola vez. Si ya no la
tiene a mano, un comando en la Pi la muestra, también desde un PC por SSH:

```
cat ~/StyXmtr/PlutoService/schluessel.txt
```

La clave no cambia hasta que borre el archivo. Entonces el servicio crea una
nueva en el siguiente arranque, y cada PC tiene que introducirla de nuevo. Así
deja fuera, por ejemplo, a un PC que ya no debe tener acceso.

Si en la Pi ya funciona el servicio de LogRunner, el script no instala un
segundo al lado, porque ambos usan el mismo puerto. Pregunta si debe
desactivar el servicio de LogRunner. Por cierto, StyXmtr en el PC se conecta
igual de bien al servicio de LogRunner.

#### StyXmtr-Bridge: la Raspberry Pi 5 como puente hacia el ordenador de la estación

Si el ADALM-Pluto o uno de sus parientes está montado cerca de la antena
parabólica, normalmente se conecta al ordenador de la estación con un cable
Ethernet. Con la StyXmtr-Bridge, StyXmtr también permite hacer este enlace
por WLAN. La Raspberry Pi 5 se encarga entonces de todo el procesado de señal
y solo envía al ordenador de la estación la cascada, el espectro y el audio. A
0,768 MS/s, la cantidad de datos baja así a una doceava parte aproximadamente.
StyXmtr en el ordenador de la estación solo sirve entonces para mostrar,
manejar y para la entrada y salida de audio.

Para usarlo en el PC, elija *Pluto a través de StyXmtr-Bridge* (apartado 3.1). Como
el Pluto y la Raspberry Pi 5 están unidos directamente por un cable de red y
ningún router reparte direcciones, los dos necesitan una dirección IP fija. Si
su WLAN usa el mismo rango de direcciones que el Pluto, por ejemplo los dos en
192.168.1.x, la toma RJ45 de la Pi debe configurarse de modo que solo hable
con el Pluto. Con el NetworkManager de Raspberry Pi OS queda así, para un
Pluto en 192.168.1.100 y la Pi en 192.168.1.10:

```
sudo nmcli con add type ethernet ifname eth0 con-name pluto-koffer \
  ipv4.method manual ipv4.addresses 192.168.1.10/32 \
  ipv4.routes "192.168.1.100/32" ipv4.never-default yes ipv6.method disabled
sudo nmcli con modify "Conexión cableada 1" connection.autoconnect no
sudo nmcli con modify <su WLAN> 802-11-wireless.powersave 2
```

La segunda línea desactiva el perfil de cable anterior, que espera un router.
En un Raspberry Pi OS en alemán se llama «Kabelgebundene Verbindung 1», en
inglés «Wired connection 1». La tercera línea desactiva el ahorro de energía
del WLAN, para que el flujo de datos constante hacia el PC no se atasque.

Esto es lo que pasa por las conexiones. Lo medimos el 19 de diciembre de 2026
con una Pi 5, un Pluto a 0,768 MS/s y un WLAN en la banda de 5 GHz con una
velocidad de enlace de 540 Mbit/s, de 30 a 60 segundos cada vez:

| | Recepción | Transmisión |
|---|---|---|
| Cable Pluto → Pi | 25,6 Mbit/s | 25,7 Mbit/s |
| Cable Pi → Pluto | 25,3 Mbit/s | 25,3 Mbit/s |
| WLAN Pi → PC | 2,1 Mbit/s | 1,9 Mbit/s |
| WLAN PC → Pi | 0,13 Mbit/s | 0,4 Mbit/s |
| Pi, los cuatro núcleos de CPU juntos | 16 % | del 15 al 21 % |
| StyXmtr en el PC con Windows, a través de la Pi con la StyXmtr-Bridge | 16 % de un núcleo de CPU | 17 % de un núcleo de CPU |
| StyXmtr en el PC con Windows, Pluto directamente en el PC | unos 38 % de un núcleo de CPU | no medido |

En el cable no cambia nada al transmitir. StyXmtr mantiene siempre abierto el
flujo de transmisión hacia el Pluto, en recepción simplemente va en silencio.
Por WLAN pasa más o menos una doceava parte de los datos en bruto, porque la
Pi solo envía el resultado terminado. Al transmitir se añade su micrófono en
sentido contrario. Aun así la Pi trabaja como mucho a una quinta parte, y el
WLAN usa menos del uno por ciento de su velocidad de enlace. Si el WLAN se
debilita, por ejemplo porque la Pi está en una caja cerrada junto a la antena
o lejos del router, queda margen de sobra.

El puente alivia claramente al PC. En una comparación directa, con el mismo
layout y la baliza enganchada en un PC con Intel Core i5-13600K, StyXmtr
necesitó un 13 % de un núcleo de CPU a través de la Pi y unos 38 % con el
Pluto directamente en el PC. Al PC le queda así más o menos un tercio, porque
la baliza, QTOC y la baliza multimedia las calcula entonces la Pi. En un PC
rápido apenas se nota; en un portátil o un mini PC, sí.

Para los aproximadamente 2 Mbit/s basta con el WLAN integrado de la Pi 5. Solo
necesita un adaptador WLAN USB si el alcance no llega, por ejemplo porque la Pi
está fuera, junto a la parábola. En ese caso elija un adaptador cuyo
controlador ya esté en el núcleo de Linux. Nosotros usamos un TP-Link Archer
T3U Plus (chip RTL8812BU, controlador `rtw88_8822bu`). Raspberry Pi OS lo
reconoce sin software adicional. En cambio, los adaptadores Realtek más nuevos
con Wi-Fi 6 o 7 a menudo aún no funcionan de forma fiable en Linux, porque su
controlador para USB es todavía muy reciente.

Mantenga el WLAN en la banda de 5 GHz siempre que pueda. El enlace ascendente
de QO-100 está en 2400 MHz, justo por debajo del canal 1 de WLAN. Si el Pluto
transmite con un amplificador junto a la Pi, puede saturar el receptor de
2,4 GHz del adaptador, y la conexión se corta justo al transmitir. Nosotros
observamos algo más: el adaptador TP-Link funcionaba perfectamente en 5 GHz,
pero en 2,4 GHz perdía la conexión a los pocos segundos porque allí recibía
mucho peor. Un adaptador con el mismo chip de otro fabricante aguantó en
2,4 GHz en el mismo lugar. Por eso, pruebe su adaptador en la banda que de
verdad quiere usar antes de llevar la Pi a la parábola.

El WLAN integrado se desactiva con esta línea al final de
`/boot/firmware/config.txt`:

```
dtoverlay=disable-wifi
```

Tras reiniciar, el adaptador se llama `wlan0`. Si antes creó un perfil WLAN
para el adaptador como `wlan1`, tiene que cambiarlo a ese nombre. Compruebe
antes que puede llegar a la Pi a través del adaptador. Si no, solo podrá
acceder a ella con pantalla y teclado o a través de la tarjeta SD.

### 2.4 Versión nueva

Al arrancar, StyXmtr consulta GitHub por si hay una versión más reciente. Si la
hay, la barra de estado la muestra en verde abajo a la derecha, por ejemplo
*Nueva versión 0.7.1b1*. Un clic abre *Ajustes > Acerca de*.

![Ajustes, página Acerca de. Junto al logotipo StyXmtr busca una versión nueva.](images/es/settings_about.png)

Allí, **Descargar** baja el archivo adecuado para su equipo a su carpeta de
descargas. Una barra muestra el avance, y **Cancelar** lo detiene. GitHub
indica una suma de comprobación para cada archivo, y StyXmtr la usa para
revisar la descarga. Si el archivo llega dañado, StyXmtr lo descarta y usted
simplemente lo descarga otra vez.

En Windows, **Instalar** inicia el instalador y StyXmtr se cierra. El
instalador sustituye la versión anterior como en el apartado 2.1, y sus
ajustes se conservan.

En Linux, es decir, en la Pi y en un PC, **Instalar** descomprime el archivo y
StyXmtr se cierra. Después `install.sh` instala la nueva versión sin preguntar
nada y la inicia. Tarda unos segundos. Un servicio configurado sigue
funcionando como antes. Si la nueva versión necesita un paquete del sistema
que todavía falta, se abre un terminal con el `install.sh` de siempre, y allí
escribe la contraseña de sudo. La versión anterior queda como
`~/Programme/StyxMTR.alt-…`; las más antiguas las borra `install.sh`. Lo que
ocurrió durante la actualización está en `~/.cache/styxmtr-update.log`.

En el Mac, **Mostrar en la carpeta** le enseña el archivo. Después lo instala
como en el apartado 2.2.

**Comprobar ahora** consulta GitHub al momento. **Ver en GitHub** abre la
página de la versión nueva, donde se explica qué ha cambiado. Si no quiere que
StyXmtr se conecte a Internet al arrancar, quite la marca de *Buscar una
versión nueva al iniciar*. Sin Internet StyXmtr no dice nada. Solo *Acerca de*
indica entonces que no se pudo acceder a GitHub.


## 3. El primer arranque

En su primer arranque, StyXmtr funciona con un **transpondedor simulado**.
Verá las balizas de QO-100 y un tono, y nada de ello procede de un equipo
real. Así puede probarlo todo con calma.

### 3.1 Conectar el Pluto

Sus equipos se crean como **radios** en *Ajustes > Radio*. Un clic en
el campo de conexión, en la barra de estado, le lleva directamente allí.
Siempre se usa una sola radio, la elegida arriba en la lista.

El **transpondedor simulado** está siempre. No necesita equipo, sirve para
probar y no se puede cambiar ni borrar. Si ya usaba StyXmtr, encontrará su
Pluto con todos sus valores como radio lista, y también la StyXmtr-Bridge si la
tenía configurada.

* **Nuevo** crea una radio. Empieza con −20 dBm de potencia máxima y sin
  calibración.
* **Copiar** toma todo de la radio elegida menos la calibración y la corrección
  del reloj, porque solo valen para un equipo concreto.
* **Borrar** elimina la radio elegida al momento, sin preguntar.

Cada radio tiene:

* **Nombre**: el que quiera. Si el campo queda vacío, StyXmtr usa el modelo y
  la dirección.
* **Modelo**: ADALM-Pluto, Pluto Plus, LibreSDR, RTL-SDR o Airspy HF+
  Discovery (véase más abajo).
* **Tipo**: transmisor o receptor. Con un receptor, StyXmtr nunca transmite,
  aunque el equipo pudiera. Entonces desaparece todo lo que solo sirve para
  transmitir: el grupo de transmisión, los instrumentos TX, Split y XIT, las
  secciones Audio, Transmit y Voice-Keyer, el control del micrófono, las columnas
  de envío de HamDRM y ALT-Modem y, en los ajustes, por ejemplo la potencia
  máxima, el pedal y el manipulador CW. Las teclas del controlador MIDI y de la
  consola que transmitirían no hacen nada. Sus asignaciones y columnas quedan
  guardadas y vuelven con el próximo transmisor.
* **Frecuencias**: lo que el equipo debe recibir, entre 70 y 6000 MHz. Se
  refieren al equipo, es decir, detrás del conversor: con un LNB habitual,
  QO-100 llega a unos 740 MHz. No desbloquean márgenes de transmisión
  adicionales.
  La selección de banda solo muestra las bandas incluidas. Puede transmitir en
  2 m, 70 cm, 23 cm, 13 cm y QO-100. Las demás bandas de radioaficionado, de
  2200 m a 6 cm, son solo para recibir. Entre las bandas aparece *Band ---*.
* **Conexión** y **Dirección**: por *USB*, el Pluto aparece como dispositivo de
  red, normalmente en `ip:192.168.2.1`. Con cable de red (*Ethernet*) tiene la
  dirección que le asigne su router. Puede omitir el «ip:» delante.
  *StyXmtr-Bridge* es la Pi junto a la parábola, con su dirección
  (`plutopi.local` o algo como `192.168.1.50:52100`) y la clave de
  `~/StyXmtr/PlutoService/schluessel.txt` en la Pi. En *Dispositivo* consta
  entonces dónde encuentra la Bridge el Pluto.
* **Modo**: *Duplex* o *Simplex*. En dúplex, al transmitir en QO-100 se oye a sí
  mismo por el satélite. En símplex, la recepción calla mientras transmite, y la
  cascada y el S-meter se detienen, también los receptores de memoria. Sirve
  cuando su estación no puede recibir mientras transmite. El equipo sigue
  funcionando en ambos sentidos, así que símplex no sustituye a una conmutación
  de antena. StyXmtr sigue la baliza también entonces. La autoprueba de HamDRM y
  ALT-Modem y el ajuste TX necesitan dúplex.
* **Salida PTT**: qué activa el amplificador, véase más abajo.

StyXmtr recuerda además para cada radio: frecuencia del VFO, modo, un ancho de
filtro ajustado a mano, corrección del reloj, frecuencia de muestreo, potencia
máxima, potencia y potencia de Tune, búfer de transmisión, modo 2R2T y antenas,
calibración, ganancia de RF, HW AGC, conversores, offsets, corrección por baliza,
nivel sin baliza y los relés USB. Todo lo demás vale para todas las radios.

Al cambiar de radio, StyXmtr cierra la conexión y espera a *Conectar*. Después,
el VFO vuelve a la última frecuencia que usó con esa radio, en el mismo modo.
La primera vez, una radio nueva toma la frecuencia y el modo de la anterior. Si
no puede recibir esa frecuencia, el VFO empieza al principio de su margen.
Durante la transmisión, el cambio está bloqueado. Tipo, frecuencias y conexión
se cambian con la conexión cerrada.

*Conectar* abre el equipo. Una vez conectado, el botón se llama *Desconectar* y
cierra la conexión. Más rápido es con **Connect**, a la izquierda en
la barra de estado, que con la conexión abierta se llama **Disconnect**.
StyXmtr recuerda la última radio usada y vuelve a empezar con ella en el
siguiente arranque.

#### La salida PTT de la radio

Con *Firmware*, el Pluto conmuta su salida PTT por sí mismo en cuanto StyXmtr
transmite. Así lo hace, por ejemplo, el firmware PlutoDVB2. El Pluto Plus ofrece
además *MIO0 (Pluto Plus)*: entonces StyXmtr conmuta directamente el optoacoplador
del equipo. Solo funciona por la red, con una conexión cifrada (SSH) y una clave en
lugar de una contraseña. Se prepara una sola vez:

1. Crear una clave sin contraseña: `ssh-keygen -t ecdsa -f pluto_ecdsa`. Ambos
   archivos van en la carpeta `.ssh` de su carpeta de usuario. Tiene que ser
   ECDSA, el Pluto no conoce Ed25519.
2. Entrar con `ssh root@` y la dirección del Pluto y añadir allí el contenido de
   `pluto_ecdsa.pub`: `mkdir -p /root/.ssh` y después
   `echo 'contenido del archivo' >> /root/.ssh/authorized_keys`.
3. Ejecutar `device_persistent_keys` en el Pluto. De lo contrario, la clave
   desaparece con el siguiente reinicio del Pluto.

Con la StyXmtr-Bridge, la clave va en la Pi, pues es ella la que conmuta.

*Probar PTT* activa la salida medio segundo, sin RF. Un amplificador conectado pasa
mientras tanto a transmisión. La prueba solo funciona sin conexión y no a través de
la Bridge. Si StyXmtr no alcanza la salida, no transmite e indica el motivo.

Los relés USB conmutan además de este ajuste. Están en **Control IO**.

#### Un receptor RTL-SDR

También un receptor USB con RTL2832 sirve como radio. Cree una radio con
**Nuevo** y elija el modelo **RTL-SDR**. Solo puede recibir, por eso el tipo
está fijado. Como dirección, `rtl:0` es el primer receptor y `rtl:1` el segundo.
Si tiene varios, use mejor el número de serie, por ejemplo `rtl:00000001`. Así
StyXmtr lo encuentra también en otro puerto.

StyXmtr habla con el receptor mediante la biblioteca librtlsdr, que no viene
incluida:

* **Windows**: ponga `rtlsdr.dll` (64 bits) y `libusb-1.0.dll` en la carpeta
  `StyXmtr\RTL` de su carpeta de usuario. El receptor necesita además el
  controlador WinUSB, que instala el programa Zadig.
* **Raspberry Pi y Linux**: el paquete `librtlsdr2`, en sistemas más antiguos
  `librtlsdr0`.
* **Mac**: `brew install librtlsdr`.

El receptor también puede estar en el ordenador de la StyXmtr-Bridge, por
ejemplo en la Raspberry Pi. Elija entonces *StyXmtr-Bridge* como **Conexión**.
La dirección y la clave son las de la Bridge, y en *Dispositivo* va el receptor,
por ejemplo `rtl:0`. En ese caso la biblioteca librtlsdr debe estar en el
ordenador de la Bridge. Si allí hay también un Pluto, cree para él una radio
propia y cambie con la selección.

Esto es distinto del Pluto:

* Las frecuencias van de 24 a 1766 MHz. Hasta ahí llegan los sintonizadores R820T
  y R828D, otros receptores alcanzan menos. QO-100 funciona con un LNB habitual.
* Las frecuencias de muestreo son 0,768, 1,344 y 2,304 MS/s. En una prueba, más
  no llegaba completo.
* StyXmtr escribe la corrección del reloj en cada conexión, porque el receptor la
  olvida. Los modelos sencillos se desvían a menudo varias decenas de ppm.
* La ganancia de RF salta en los pasos del sintonizador.
* En Windows, el receptor sigue ocupado después de *Desconectar* hasta que cierre
  StyXmtr. Solo entonces puede usarlo otro programa.
* Sin baliza, el S-meter es solo orientativo. Su referencia procede del Pluto.
  Ajústelo con una señal conocida en **Nivel sin baliza**.

Si elige el modelo RTL-SDR en un Pluto ya creado, StyXmtr guarda su dirección y
sus valores y los recupera cuando vuelve a cambiar el modelo. El tipo sigue
entonces en receptor hasta que usted lo cambie.

**Atención:** desconecte la antena del receptor cuando transmita cerca con otro
equipo. Demasiada potencia destruye su entrada.

#### Un Airspy HF+ Discovery como receptor

Para onda corta y más abajo es adecuado un Airspy HF+ Discovery. Cree una radio
con **Nuevo** y elija el modelo **Airspy HF+ Discovery**. También solo puede
recibir y siempre va por USB. La dirección `airspyhf:0` es el primero. Si tiene
varios, use el número de serie.

StyXmtr habla con él mediante la biblioteca libairspyhf, que no se incluye:

* **Windows**: ponga `airspyhf.dll` (64 bits) y las DLL que la acompañan
  (`libusb-1.0.dll` y `pthreadVC2.dll`) en la carpeta `StyXmtr\AIRSPY` de su
  carpeta de usuario.
* **Raspberry Pi y Linux**: el paquete `libairspyhf1`.
* **Mac**: `brew install airspyhf`.

Lo que cambia respecto al Pluto:

* Recibe de 0,5 kHz a 31 MHz y de 60 a 260 MHz. Entre medias y por encima no
  recibe nada, tampoco QO-100 con un LNB habitual.
  Si gira el VFO hacia ese hueco, salta al otro lado. StyXmtr rechaza una
  frecuencia tecleada dentro de él.
* La frecuencia de muestreo es siempre 0,768 MS/s.
* Viene calibrado de fábrica. Su corrección de reloj se suma al valor de
  fábrica, StyXmtr no cambia nada en el equipo de forma permanente.
* La ganancia de RF va en pasos de 6 dB, el más alto conecta el preamplificador.
* Hasta 30 MHz, S9 es −73 dBm. La referencia procede del Pluto y aquí es solo
  orientativa. Ajústela con una señal conocida en **Nivel sin baliza**.

Desconecte también su antena cuando transmita cerca.

### 3.2 La configuración

Si LogRunner ya tiene una configuración del Pluto
(`~/LogRunner/plutotrx/AdalmPluto.json`), StyXmtr lee sus valores: LNB,
frecuencia de muestreo, ganancia, potencia de transmisión, etc. StyXmtr nunca
escribe en ese archivo. Un archivo propio se indica con
`--config <archivo.json>`.

StyXmtr guarda sus propios ajustes en un archivo de su carpeta de usuario:
`~/StyXmtr/StyXmtr.ini`, en Windows `C:\Users\<nombre>\StyXmtr\StyXmtr.ini`.
Ahí están la frecuencia, el modo, los presets del ecualizador, la última
conexión y todo lo demás que ajuste en StyXmtr. Puede hacer una copia de
seguridad, copiarlo a otro ordenador o borrarlo para empezar de cero, con
StyXmtr cerrado. En cada arranque StyXmtr deja al lado una copia `StyXmtr.ini.bak`. Si se pierden ajustes, cierre StyXmtr y cambie el nombre de la copia a `StyXmtr.ini`. Si al arrancar el archivo tiene menos de la mitad de entradas que la copia, la copia antigua se queda como está. StyXmtr no usa el registro. *Ajustes > Acerca de* muestra dónde está todo.

### 3.3 Habilitar la transmisión

La transmisión viene habilitada de fábrica. Si quiere bloquearla, por ejemplo
para una demostración, arranque StyXmtr con `--no-tx`:

```
styxmtr --no-tx
```

La potencia máxima con la que transmite StyXmtr se fija con *Potencia máxima* en
*Ajustes > Radio* (capítulo 10). Si el Pluto está conectado, StyXmtr
se reconecta brevemente tras un cambio, nunca en mitad de una transmisión. En
QO-100 rige: su señal debe llegar más débil que la baliza. Empiece bajo y vaya
subiendo.


## 4. La ventana principal de un vistazo

A la izquierda está la cascada grande, con la indicación de frecuencia debajo.
Más abajo se despliegan las secciones que necesite en cada momento, como
*Detalle* o *Audio*. A la derecha está la barra lateral con medidores, banda y
modo, VFO, volumen y el PTT. Abajo del todo está la barra de estado.

![La ventana principal en QO-100 con el diseño claro. La baliza está enganchada y la escala va en S.](images/es/main_qo100.png)

### 4.1 La barra lateral

![La barra lateral con instrumentos, banda, VFO, volumen y PTT.](images/es/sidebar.png)

El botón **<** arriba a la derecha, encima del bandscope, pliega la barra lateral. La cascada ocupa entonces todo el ancho de la ventana y el botón muestra **>**. Un clic en él trae de vuelta la barra lateral. StyXmtr recuerda si está abierta. Sin la barra lateral tampoco está el botón PTT; puede seguir transmitiendo con la tecla ^ y por las demás vías de PTT. Mientras la barra lateral está plegada, StyXmtr muestra los instrumentos arriba a la derecha del espectro: el grupo RX al recibir, el grupo TX al transmitir, sin el grupo Estado. Las barras siguen el estilo de medidores que haya elegido (apartado 4.2).

Arriba del todo están los **Medidores** (apartado 4.2). Debajo hay
cuatro listas para banda, modo, filtro y NR. No llevan título: cada valor dice
a qué pertenece, *Band 13cm/3cm*, *Mode USB*, *Filter FIL 2*, *NR Off*.
Si su Pluto tiene dos entradas y salidas (firmware `2r2t`), encima de Band
está *ANT RX1/RX2* y encima de Mode *ANT TX1/TX2* (apartados 5.5 y 7.2). Ambas solo aparecen con el **modo 2R2T** activado en *Ajustes > Radio*.
Debajo están **Auto notch** y **HW AGC** y luego el **Silenciador** (apartado 5.7). Sigue un
campo para la
frecuencia con la unidad al lado (Hz, kHz o MHz): escriba la frecuencia y
pulse Intro. Puede separar los miles con espacios, como en la indicación
grande, por ejemplo `10 489 750` en kHz, o con puntos. Una unidad escrita al final
(`145,5 MHz`, `145500k`) tiene prioridad sobre la lista. No hacen falta puntos ni comas: si la unidad elegida no da una
frecuencia que StyXmtr reciba, el campo toma la que sí la da. `144` es 144 MHz,
`144300` es 144,300 MHz, `10489750` es 10489,750 MHz. Después vienen los botones del VFO con RIT, XIT, Auto-VFO y
Auto-RIT (capítulo 6), luego las teclas **AF-Set 1** y **AF-Set 2** (los juegos AF), debajo el **Volumen**, rotulado *AF*, y **MIC**, y abajo del todo AF Mute y Mic Mute.

Un juego AF es una pareja de altavoz y micrófono, por ejemplo los auriculares
con micrófono, o el micrófono de sobremesa con los altavoces del PC. Qué
dispositivos pertenecen a cada juego se elige en *Ajustes > Audio* (capítulo
10). Un clic en la tecla cambia al momento, y la tecla del juego activo aparece
resaltada. Al pasar el ratón por encima, muestra sus dispositivos. Con el juego
cambian también el volumen y todo lo de la sección Audio (apartado 7.3). **MIC**
es la ganancia del micrófono de la sección Audio, aquí otra vez a mano.

Qué modos ofrece la lista **Modo** lo decide usted en
*Ajustes > Apariencia* (capítulo 10).

Cuatro botones cambian cosas con rapidez. **AF Mute** apaga el audio de
recepción; en USB-D, LSB-D, CW-D y CW-R-D está bloqueado, porque allí el programa
recibe siempre la recepción. **Mic Mute** silencia el micrófono: StyXmtr transmite entonces
silencio y el VOX no conmuta. **VOX** y **Roger beep** activan y desactivan
estas dos funciones. Con VOX no hay roger beep. **Roger beep** activa el tipo
que eligió por última vez en la sección Audio: el tono Quindar o la CW ID. El
botón lleva el nombre de ese tipo: **Roger beep** con el tono Quindar, **CW
ID** con la CW ID.

Encima, bajo el título Transmit, **PWR** fija la potencia de transmisión, con la
misma escala que la potencia TX-Tune (apartado 7.1). Al lado se ve enseguida
cuántos dBm resultan. Qué significa 100 % lo fija la potencia máxima en *Ajustes
> Radio* (capítulo 10). Con PWR del todo a la derecha se ve la
potencia máxima en dBm. Si cambia la potencia máxima durante una transmisión,
StyXmtr se reconecta en cuanto termina la transmisión.

El botón grande **PTT** cambia entre recepción y transmisión y se pone rojo
mientras transmite. Debajo están los botones de las secciones, en dos grupos
uno debajo del otro, cada uno ordenado alfabéticamente. La **fila
de paneles 1** reúne los indicadores Beacon sync, Detail, MM beacon y S-Plot;
la **fila de paneles 2**, todo lo que va de Audio a Voice-Keyer. Un clic abre
una sección y un segundo clic la cierra. En Def#2 y Def#3 las dos filas están en
cambio como barras encima de las secciones (apartado 4.5).

Todos los botones y los valores de las listas de la ventana principal son
iguales en todos los idiomas, en inglés. Un colega con StyXmtr en francés ve
los mismos botones que usted. Los títulos, rótulos, avisos y el diálogo
*Ajustes* siguen el idioma elegido. La tabla del apartado 4.4 indica qué botón
abre cada sección.

Si la ventana se estrecha, la frecuencia grande pasa por encima de los
controles de la cascada. Así todo cabe en una pantalla de 1280 píxeles de
ancho si pliega la columna Memory del borde izquierdo. Desplegada, StyXmtr
necesita algo menos de 1600 píxeles.

### 4.2 Medidores

Los medidores forman tres grupos. **RX** para recibir: AF, Nivel, S y S/N.
**TX** para transmitir: ALC, MIC, PO y PTT. **Estado** para el Pluto: Baliza,
FPGA y RF. El título **Medidores** está sobre el bandscope grande, a la altura
de la primera fila de marcas de memoria.

**S** muestra la intensidad de la señal. En QO-100, StyXmtr la calibra con la
baliza: la baliza cuenta como S9, medida como su potencia repartida por igual
en sus 800 Hz. Así S9 se mantiene estable aunque la traza de la baliza pulse
al ritmo de sus datos. Una señal SSB tan fuerte como la baliza marca más o
menos S9, una portadora de la misma potencia bastante más. Si pone la unidad
en dBm o dBµV, StyXmtr toma la baliza como −93 dBm. Esos valores son una
escala ligada a la baliza, no un nivel medido en la entrada. En 2 m, 70 cm,
23 cm y 13 cm rige S9 = −93 dBm según la IARU Región 1, y se refiere a una
portadora sin modular en la entrada. Allí StyXmtr estima el nivel a partir de la
ganancia de RF, véase el capítulo 10. **S/N** es la relación señal/ruido en el
filtro. En rigor es (S+N)/N, señal y ruido juntos frente al ruido solo, así que un punto libre muestra unos 0 dB. La indicación promedia 0,3 s y nunca baja de 0,0 dB, porque un valor menor solo sería la oscilación del ruido. Tras calibrar, la referencia de ruido sigue a la ganancia de RF, de modo que puede cambiarla después. También influye el ancho del filtro (FIL 0 a FIL 3), porque StyXmtr ajusta la referencia de ruido al ancho de banda de ruido del filtro elegido. Una señal estrecha, como una baliza o una portadora de CW, muestra por eso más S/N con un filtro estrecho, igual que también se oye más clara. Compare valores solo si se midieron con el mismo filtro. Mientras transmite, **PO** muestra la potencia de pico en la salida del Pluto en dBm y **ALC** el control
que protege al transmisor de la sobremodulación. PO queda 6 dB por debajo de la potencia ajustada: con 0 dBm y Tune con seno, PO muestra −6 dBm. No es un error. La potencia ajustada vale para muestras de transmisión a plena escala (0 dBFS), pero StyXmtr solo las lleva hasta −6 dBFS y guarda ese margen contra la sobremodulación. PO calcula la potencia a partir del ajuste y del pico de las muestras de transmisión, así que muestra lo que el Pluto entrega de verdad. Un medidor de potencia en la salida también debería indicar unos 6 dB menos. **RF** y **FPGA** son
temperaturas dentro del Pluto en °C. Si en verano se calienta junto a la
parábola, lo verá aquí primero.

**PTT** muestra cuánto tiempo queda hasta el temporizador PTT (sección 10). Al
recibir la barra está llena; al transmitir se encoge hacia la izquierda. Verde
significa que queda al menos la mitad, amarillo menos de la mitad, rojo el
último 5 por ciento. Si el temporizador PTT está en 0, la barra no aparece.

**MIC** muestra el nivel del micrófono o del audio de transmisión, **AF** el
audio de recepción en la tarjeta de sonido. En ambos, 0 dB = −18 dBFS. dBFS
significa «decibelios por debajo de fondo de escala»: 0 dBFS es el valor más
alto que el sistema puede representar, y todo lo que está por debajo es
negativo. **Nivel** muestra el nivel de recepción en el filtro de canal,
antes de que actúe el control de ganancia. **Baliza** indica con un punto de
color si la corrección por baliza está funcionando.

En Ajustes > Apariencia elige cómo se ven los medidores. **Medidores** tiene
dos casillas que puede marcar por separado o juntas. De fábrica ambas están
desmarcadas y todos los grupos aparecen sin título. *Nombres de grupo* pone RX,
TX y Estado encima, alineados a la izquierda. Con *Cambio de grupo RX/TX* ve
solo RX al recibir y solo TX al transmitir; Estado se queda siempre. El espacio
es tan alto como el mayor de los dos grupos, para que nada salte debajo. Con
las dos casillas marcadas, el grupo visible conserva su nombre.
**Medidores de nivel** vale para todas las barras, también para el vúmetro de
Audio. *Segmentos* divide todas las barras por igual, en casillas estrechas de 4 px. *Continua* muestra las zonas de color sin división como fondo, y sobre ellas una sola raya sigue al nivel. *Barra* tiene el mismo fondo, pero lo rellena con brillo desde 0 hasta el nivel, sin huecos. **Inercia de los medidores** calma las barras. *Sin* muestra cada
lectura al instante; es el ajuste de fábrica. *Media* sube al instante y baja
en unos 300 ms, más o menos como un vúmetro. *Fuerte* sube en unos 100 ms y
baja en unos 1,5 s. La marca de pico sigue siempre el valor real. PTT, RF y
FPGA no tienen inercia.

### 4.3 La barra de estado

En el extremo izquierdo está la radio en uso. Un clic en ella abre la página
*Radio* de los ajustes. Si el nombre es demasiado largo, el ratón lo muestra
entero. Al lado hay dos botones. **Connect** abre la conexión elegida en
*Radio*. Una vez abierta, el botón se llama
**Disconnect** y la cierra; una transmisión en curso termina. Al lado,
**Settings** abre los ajustes.

Después viene la conexión con un punto: verde significa
abierta, amarillo «abriendo», gris cerrada. Un clic en ella abre *Radio*. A continuación vienen la frecuencia y el modo. Mientras transmite,
aparece ahí un **On Air** rojo.

Luego viene el flujo de datos: la frecuencia de muestreo, los bloques
perdidos y los cortes de audio. Si estas cifras suben, algo se atasca entre el
Pluto y el ordenador. Siguen el estado de la baliza y los mensajes de error.
Si StyXmtr rechaza transmitir, ahí aparece también el motivo, por ejemplo que
la frecuencia cae sobre una baliza. En el extremo derecho aparecen *Nueva
versión*, si la hay, y **Exit** en pantalla completa.

### 4.4 Las secciones

| Sección | Botón | Contenido | Apartado |
|---|---|---|---|
| Audio | Audio | micrófono, ecualizador, VOX, silenciar RX, roger beep, CW ID | 7.3 |
| Baliza MM | MM beacon | baliza multimedia | 8.3 |
| Bandscope | Bandscope | resolución, velocidad, función de ventana, colores, zoom, picos | 5.3 |
| CW Decoder | CW Decoder | escribir como texto el CW recibido | 5.9 |
| Detalle | Detail | espectro y cascada alrededor del VFO y del audio | 5.4 |
| FreeDV | FreeDV | RADE V1 y V2 | 7.6 |
| HamDRM | HamDRM | transmitir y recibir imágenes digitales y archivos pequeños | 7.8 |
| ALT-Modem | ALT-Modem | intercambiar imágenes y archivos pequeños más rápido o con menos señal, solo entre StyXmtr | 7.9 |
| Memory | Memory | teclas de memoria | 6.4 |
| Recepción | Receive | HW AGC, ganancia RF, filtro, NR, notch, desviación FM | 5.5 |
| Recording | Recording | grabar la recepción, transmitir grabaciones, grabar y reproducir I/Q | 7.7 |
| S-Plot | S-Plot | evolución de la intensidad de señal | 5.6 |
| Sinc. baliza | Beacon sync | baliza central, desviación, estado | 8.1 |
| Transmisión | Transmit | potencia, compresor, ancho de banda | 7.2 |
| Transcripción | Transcription | transcribir y traducir la recepción | 5.8 |
| Tune | Tune | ayuda de sintonía | 7.1 |
| Voice-Keyer | Voice-Keyer | ocho memorias de voz | 7.5 |

Sinc. baliza, Detalle, Baliza MM y Gráfico del S-meter forman la **fila de
paneles 1**; todas las demás, la **fila de paneles 2**. Sinc. baliza y Baliza MM
solo aparecen mientras StyXmtr trabaja en QO-100, FreeDV solo con la biblioteca
RADE. StyXmtr recuerda qué secciones estaban
abiertas.

### 4.5 Dos formas básicas

En *Ajustes > Apariencia* elige cómo se ordenan las secciones bajo la cascada. Def#1 tiene una forma básica, Def#2 y Def#3 la otra. Un layout propio toma la forma básica del layout desde el que lo guardó.

En **Def#1** todas las secciones están una debajo de otra y toda la
ventana se desplaza. Cada botón bajo PTT activa y desactiva su
sección por separado, tantas a la vez como quiera.

Def#2 es el predeterminado en una instalación nueva. **Def#2** y **Def#3**
dividen la zona bajo la cascada en dos partes:

* **Arriba la fila de paneles 1, los indicadores:** Sinc. baliza, Detalle, Baliza MM y Gráfico del S-meter. De fábrica solo se ve uno a la vez. Un clic en otro botón cambia el indicador, un segundo clic en el mismo lo cierra. Los cuatro tienen entonces la misma altura, así nada salta al cambiar. Sin marcar **Fila de paneles 1: Solo un panel a la vez**, varios indicadores quedan uno debajo de otro, cada uno con la altura que necesita su contenido.
* **Debajo la fila de paneles 2, los controles:** ALT-Modem, Audio, Bandscope, CW Decoder, Recepción, FreeDV, HamDRM, Memory, Recording,
  Transmisión, Transcription, Tune, User-Btn y Voice-Keyer, tantos a la vez como quiera (o solo uno, vea
  **Solo un panel a la vez** en el capítulo 10). Esta parte
  llena el resto de la ventana y se desplaza por sí sola. Su barra de botones
  se queda fija. Cada sección ocupa solo la altura que necesita su contenido.

En Def#2 y Def#3 los botones no están bajo PTT, sino como barra justo encima de
su parte. Así la cascada y el
indicador se quedan quietos mientras recorre los controles.

Si la ventana es demasiado baja para ello, crece sola. Al abrir arriba una
vista, StyXmtr alarga la ventana hacia abajo hasta que caben la vista, la barra
de botones de la fila de paneles 2 y una parte de los controles de debajo. Al
abrir abajo un área, la ventana se hace lo bastante alta para mostrarla
entera. Nunca toma más que la altura de la pantalla, y no vuelve a encogerse
al cerrar algo. Maximizada o a pantalla completa, el tamaño no cambia.


## 5. Recibir

### 5.1 La cascada grande

La curva de arriba muestra el espectro, y debajo corre la cascada.

Un clic sintoniza esa frecuencia, y la línea roja muestra la frecuencia de
recepción. La rueda del ratón mueve el VFO un paso. También funciona con Magic
Mouse y trackpad: un clic de rueda, un paso.

También puede **arrastrar** la línea roja. Sobre ella, el puntero se convierte en
una flecha doble horizontal. Mantenga pulsado el botón izquierdo del ratón y la
línea sigue al puntero hasta que lo suelte, y el audio también. La frecuencia se
ajusta al paso de sintonía, es decir, al dígito subrayado del indicador grande de
frecuencia. Sin zoom, cada píxel abarca unos cientos de hercios. Para los últimos
hercios, amplíe con el zoom o use la rueda del ratón.

En el modo CENT la línea no se puede arrastrar, porque allí la imagen se mueve
con el VFO. Tampoco se mueve al transmitir ni en RADE. Si una transmisión empieza
mientras arrastra, el VFO se queda donde está en ese momento.

Encima de la cascada, una franja muestra los anuncios DX de la baliza
multimedia y sus teclas de memoria ocupadas, cada uno sobre su frecuencia.
De cada rótulo baja una línea discontinua vertical hasta la cascada, también
de la marca *FreeDV* (apartado 7.6).
Cuántas filas tiene esa franja se ajusta en *Ajustes > Apariencia*.

Debajo de la cascada, una franja de colores muestra el **plan de banda**: en
QO-100 el del transpondedor de banda estrecha, en 2 m, 70 cm, 23 cm y 13 cm
el plan de banda del DARC para la Región 1 de la IARU. Indica dónde están CW,
SSB, digitales, balizas, FM, repetidores y satélites.

**Mode Follow Bandplan**, en *Ajustes > Apariencia*, ajusta el modo según el plan de
banda. De fábrica está desactivado. Si lo marca, StyXmtr cambia el modo en cuanto el VFO
se detiene en otro segmento:

| Segmento | Modo |
|---|---|
| CW y balizas | CW |
| Digital en QO-100, MGM en 2 m | USB-D |
| SSB | USB |
| FM y repetidores, además DIGI en 2 m (packet radio y APRS) | N-FM |
| MIX, SAT, ATV, DATV, LINK/DV, en QO-100 la baliza central y la superior | se queda como está |

Si después elige otro modo a mano, vale hasta el segmento siguiente. También se queda lo
que ya encaja, por ejemplo CW-R en el segmento de CW o RADE V2 en el digital. Las teclas
de memoria, los receptores de memoria y las etiquetas de frecuencia traen su propio modo,
que tiene prioridad. Lo mismo vale para WSJT-X y otros programas que sintonizan por
rigctld o TCI en un modo de datos. Mientras transmite no cambia nada. En las bandas sin
franja del plan de banda, como la onda corta, la casilla no hace nada.

Sobre la cascada hay además etiquetas verdes: las etiquetas de frecuencia. De
fábrica son cinco en QO-100: **WSJT-X** en 10489,540 MHz, **FreeDV** en
10489,640 MHz, **HamDRM** en 10489,630 MHz, **BC** para Broadcast en
10489,855 MHz y **EM** para Emergency, es decir, emergencias, en 10489,860 MHz.
Al pasar el ratón por encima, StyXmtr muestra la frecuencia y la descripción. Un
clic sintoniza allí y ajusta también modo, filtro y NR. De fábrica, WSJT-X y
HamDRM pasan a USB-D, FreeDV a RADE V2, BC y EM a USB con FIL 1 y NR OM-LSA.
En *Ajustes > Etiquetas frec.* elige qué etiquetas se ven
y añade las suyas (sección 10).

Con la baliza enganchada, StyXmtr no transmite en ningún punto entre
10489,745 y 10489,755 MHz. Ese tramo pertenece a la baliza central. Si
sintoniza allí y pulsa el PTT, StyXmtr se niega y explica el motivo en la
barra de estado. Antes de enganchar solo está bloqueada la propia baliza.

La cascada sigue oscura también en el diseño claro. Sobre fondo claro, las
señales débiles desaparecen.

### 5.2 Tramo y colores

Debajo de la cascada se ajusta lo que muestra. En **modo FIX** muestra un
tramo fijo, que se elige con *Edge 1* a *Edge 7*. En una banda directa, FIX
muestra toda la ventana que el Pluto está muestreando. En **modo CENT** el
tramo acompaña al VFO. Su anchura se elige en *Span*, de ±2,5 kHz a ±1 MHz. Solo se ofrece lo que permite la
**frecuencia de muestreo**: hasta ±250 kHz con 0,768 MS/s, ±500 kHz con
1,344 MS/s, ±750 kHz con 2,304 MS/s y ±1 MHz con 3,072 MS/s. Si baja la
frecuencia, StyXmtr toma el tramo más ancho que aún cabe y vuelve a su elección
con la frecuencia más alta.

En modo FIX también puede **ampliar** la imagen en la lista *Modo*:
*FIX x2* a *FIX x16* activan FIX con ese nivel de zoom, *FIX (fixed edges)* solo
equivale a 1x. Solo se ofrecen los niveles que dejan una vista de al menos 5 kHz. El Bandscope muestra entonces solo una parte del
tramo fijo, con *4x* una cuarta parte. Abajo en el Bandscope, justo encima del
plan de banda, aparece una barra horizontal. Su cursor indica qué parte está
viendo. Arrástrelo, haga clic a su lado o gire la rueda del ratón sobre la
barra, y la vista se desplaza. Un doble clic en la barra devuelve la vista al
VFO. Mientras arrastra el cursor, StyXmtr calcula la imagen en grueso
(*coarse*) para que siga más rápido. Al soltarlo vuelve a valer su resolución.
Con un nuevo nivel de
zoom la cascada empieza de nuevo.

En CENT y con zoom, el Bandscope muestra también el filtro de recepción, igual
que la vista de detalle: un área clara con dos bordes rojos discontinuos. En FIX
1x solo se ve la línea del VFO, porque el filtro tendría apenas unos píxeles de
ancho.

![Zoom 8x en QO-100. La barra abajo en el Bandscope muestra dónde está la vista. El VFO queda a la derecha, fuera, y la flecha del borde lo señala.](images/es/main_zoom.png)

La rueda del ratón sobre el Bandscope sigue moviendo el VFO. El VFO puede salir
de la vista, y la vista no lo sigue. Una flecha en el borde izquierdo o derecho
indica entonces de qué lado está el VFO. Para sintonizar una frecuencia de la
vista, haga clic sobre ella como siempre.

Con los botones de VFO *VFO A*, *VFO B*, *A = B*, *B = A* y *A ⇄ B* es
distinto: saltan a otra frecuencia. Si queda fuera de la vista, la vista salta
con ella y pone el VFO en el centro, hasta donde lo permiten los bordes. Si
queda dentro de la vista, la vista se queda donde está. Las teclas de memoria
*M1*, *M2*, etc. hacen lo mismo, también cuando las llama por MIDI o rigctld.

Con el zoom la resolución también se vuelve más fina. StyXmtr calcula de nuevo
el espectro de la vista, y con *16x* los puntos de frecuencia quedan dieciséis
veces más juntos. Así se separan señales que sin zoom se funden en una sola
raya. Como cada punto abarca menos ancho de banda, también recoge menos ruido,
unos 12 dB menos con *16x*. StyXmtr lo compensa: el ruido se queda a su altura
al ampliar, y la escala S se desplaza con él. Una señal sigue marcando su valor
S y destaca más claramente sobre el ruido. El *Nivel ref.* conserva su ajuste.

**Nivel ref.** y **Rango** controlan los colores. El nivel de referencia fija
a partir de dónde se aclara la imagen, el rango cuántos dB abarca la escala
de colores. Funciona como el brillo y el contraste de un monitor.

La **línea S9** del espectro se puede agarrar con el ratón. Sobre ella el
puntero se convierte en una doble flecha vertical. Si arrastra la línea hacia
arriba, la pantalla se expande: el borde inferior con el ruido se queda donde
está y la zona entre el ruido y S9 gana altura. Arrastrada hacia abajo, se
comprime de nuevo. StyXmtr ajusta el nivel ref. y el rango para que S9 quede
bajo el puntero, y ambos reguladores le siguen. Con Mayús pulsada solo
desplaza la escala; el rango se mantiene. Un doble clic en la línea devuelve
ambos a 0 dB y 60 dB. Un clic en la línea no sintoniza. Cuando uno de los
reguladores llega a su tope, la línea se detiene. El nivel ref. va de −20 a
+40 dB, hacia arriba tanto como en Detalle, así que desde el ajuste inicial S9 puede llevarse hasta el borde
superior. La línea solo existe con la
unidad S, dBm o dBµV y una referencia para S9 (vea *Unit* en 5.3). Con dBm y
dBµV es la línea amarilla en −93 dBm o 14 dBµV. El rango se ajusta en pasos
de 1 dB.

### 5.3 Sección Bandscope

![La sección Bandscope.](images/es/rig_scope.png)

Cada lista pone su nombre delante del valor, por ejemplo *Resolution coarse*. Las listas están en tres grupos. En **Bandscope** está lo que vale para el espectro y la cascada a la vez (*Window* y *Colors*). En **Cascada** están *Speed* y *Levels*. **Espectro** tiene tres columnas: *Resolution* y *Smoothing*, al lado *Peak*, *Peak label* y *Unit*, y a la derecha *Max hold* con su casilla debajo.

**Resolution** (resolución) va de *coarse* a *very fine*. Más fina separa señales muy
próximas, pero necesita más tiempo de cálculo. **Speed** ajusta lo rápido que
corre la cascada (*fast*, *medium*, *slow*).

**Levels** decide cómo reparte la cascada sus colores. Con *Auto* los busca ella sola: el ruido queda en la parte baja y oscura de la escala de colores y conserva sus gradaciones finas, las señales se vuelven claras. Con *Ref/Range* usa el nivel de referencia y el rango como el espectro, igual que SDR#. Entonces esos dos controles ajustan también la cascada. *Levels* vale igual para las cascadas de *Detail*, alrededor del VFO y del audio. Con *Ref/Range* siguen allí los propios controles de nivel de referencia y rango de la vista Detail.

**Window** elige la función de ventana para el cálculo del espectro: Hann,
Blackman-Harris, Youssef-Touil o Kaiser-Bessel. Piense en ellas como en
distintas lentes. Una muestra las señales con más nitidez, otra hace que las
señales fuertes se derramen menos sobre sus vecinas. Hann sirve casi siempre.

**Colors** elige el esquema de colores para todas las pantallas a la vez:
Bandscope, Detalle, AF, baliza MM y S-Plot. *StyXmtr Def#1*, *StyXmtr Def#2* y *StyXmtr Def#3* van del azul noche al
turquesa y al amarillo, hasta casi blanco, con la curva amarilla. Solo se
distinguen en el área bajo la curva del espectro: Def#1 dibuja solo la línea,
Def#2 la rellena de forma uniforme y Def#3 con degradado. De fábrica está
Def#1. *Spectravue* procede del programa SDR del mismo nombre y va del negro al azul, turquesa y verde, hasta el amarillo, rojo y rosa; también aquí las curvas son naranjas. Al cambiar se recolorea también lo que
ya está en la cascada.

Además, StyXmtr trae diez esquemas de color como archivos: las paletas de
cascada que Alexandru Csete reunió para SatNOGS (Black-white, Blue-white,
Current, Glow, Linrad, Nature, RGB1, RGB2 y SDR#) y *WebSDR*, con los colores de las páginas WebSDR, del negro al azul, violeta y naranja, hasta el amarillo y el blanco. En el primer arranque StyXmtr los crea en la carpeta de esquemas propios.
Allí los cambia, renombra o borra como los suyos. Lo que borre no vuelve. Si uno
de sus esquemas ya se llama igual, el suyo queda intacto.

Cada esquema de colores fija también cómo dibuja StyXmtr el área bajo la curva
del espectro. En un esquema propio lo elige en *Ajustes > Esquemas de color*,
en **Área**, y lo guarda con *Guardar*, igual que los colores. *Degradado*
dibuja del color de la curva, intenso en el nivel de ruido y pálido hacia el
borde inferior. Así dibujan también StyXmtr Def#3 y Spectravue. *Uniforme* rellena
el área con la misma intensidad en todas partes. *Solo línea* omite el área y
dibuja solo la curva. Vale para el bandscope y la vista de detalle. Si quiere
un esquema integrado con otra área, cree una copia con *Nuevo*. En el archivo
del esquema la elección figura como `"fill"` con `gradient`, `solid` o `line`.
Si falta el campo, como en un esquema de SDR++, vale el degradado.

**Peak** marca las 3, 5 o 7 señales más fuertes. En **Peak label**
elige lo que muestran las marcas: un símbolo, el nivel o la frecuencia.
**Unit** pone la escala en S, dBm o dBµV. En QO-100 eso solo
funciona con la baliza enganchada, porque ella da la referencia para S9. En
2 m, 70 cm, 23 cm y 13 cm rige S9 = −93 dBm, y allí la unidad siempre se puede
elegir.

**Max hold** (retención de picos) funciona como en el IC-7300: para cada frecuencia, el
espectro guarda el nivel más alto como una fina línea blanca sobre la curva.
Así ve también una señal que aparece solo un momento. Puede elegir *Off*,
*3 s*, *10 s*, *30 s* o *Permanent*. Cuando acaba el tiempo de retención, la
línea salta en ese punto al nivel actual; con *Permanent* se queda. Si elige
el valor otra vez, la línea empieza de nuevo. Lo mismo ocurre al cambiar el
tramo, *Nivel ref.* o *Rango*.

Debajo está la casilla **Retención suavizada**. Sin la marca, Max hold guarda
los picos de las imágenes sin suavizar. Así se queda también una señal breve
que el suavizado quitaría de la curva, por eso la línea suele quedar bastante
por encima de la curva. Con la marca, Max hold usa el suavizado de
*Smoothing* y la línea queda cerca de la curva. De fábrica la
casilla está desmarcada; sin Max hold está bloqueada.

**Smoothing** suaviza la curva del espectro en cuatro pasos: *Off*, *low*,
*medium* y *high*. Mezcla cada imagen con las anteriores: el nivel de ruido se
calma, y aun así una señal nueva aparece de inmediato. Solo actúa sobre la
curva, no sobre la cascada, pero sí en todos los espectros, también en la
vista Detalle. En el bandscope grande cada paso actúa igual con cualquier
frecuencia de muestreo. Siempre entrega las mismas imágenes por segundo; a
1,344 MS/s cada imagen promedia más FFT. Por eso la cascada también avanza
igual de rápido con cualquier frecuencia de muestreo. La altura de la cascada se ajusta en *Ajustes > Apariencia*.

### 5.4 Sección Detalle

La vista de detalle tiene dos mitades, una especie de lupa. A la izquierda ve
el entorno del VFO, unos kHz a cada lado. A la derecha ve el propio audio de
recepción, es decir, lo que sale del altavoz. Cada mitad muestra espectro y
cascada, y la derecha puede mostrar también la forma de onda. Debajo elige
qué ver (*All*, *Spectrum*, *Waterfall*, *Spectrogram*, *Waveform*), además del span,
el nivel de referencia y el rango. Un clic en la mitad izquierda sintoniza el
VFO en ese punto. También puede arrastrar la línea roja del VFO en el centro, como
en la cascada grande (5.1) y con el mismo paso de sintonía. La imagen se queda
quieta y la línea la recorre junto con el filtro. Mientras tanto, un borde puede
quedar vacío. Al soltar, el VFO vuelve a estar en el centro.

Como en la cascada grande, una línea roja a la izquierda marca la frecuencia de
recepción. Dos líneas rojas discontinuas marcan el inicio y el final del filtro
elegido (FIL 0 a FIL 3), y la zona entre ellas aparece algo aclarada. La
cascada grande muestra solo la línea del VFO.

Si la mitad derecha está en *Spectrum*, una línea discontinua del tono de las líneas verticales del bandscope marca
1 kHz. Así estima el tono de un vistazo, por ejemplo al ajustarse a una
baliza. Las demás vistas no muestran la línea.

Si pone el span pequeño, la imagen se vuelve más fina. StyXmtr calcula
entonces solo la parte que ve y la muestrea con más densidad, hasta cuatro
veces más fina que de costumbre (unos 3 Hz en lugar de 11,7 Hz por punto). Así
separa dos tonos que están a pocos hercios. A cambio la imagen reacciona algo
más lenta; en el nivel más fino una línea abarca unos 0,3 s. Un tono queda además
más alto sobre el ruido, porque el ruido se reparte entre más puntos.

En WFM la mitad izquierda muestra toda la emisora de radiodifusión, hasta
±100 kHz alrededor del VFO. La derecha llega a 20 kHz, así ve también el tono
piloto en 19 kHz. StyXmtr guarda valores de span propios para WFM; los demás
modos conservan los suyos.

La mitad derecha ofrece además *Spectrogram*. Entonces muestra el audio de
recepción como espectrograma: la frecuencia en vertical, 0 Hz abajo y el span
arriba. El tiempo corre en horizontal; la columna más reciente está a la
izquierda y se desplaza hacia la derecha. A la izquierda lee la frecuencia,
abajo los segundos. Un silbido continuo aparece como una línea horizontal.

*Waveform* también corre de izquierda a derecha: lo más reciente está a la
izquierda y el eje de abajo cuenta hacia atrás desde 0 en milisegundos.

### 5.5 Sección Recepción

![La sección Recepción.](images/es/rig_rx.png)

**HW AGC** es el control automático de ganancia (CAG) dentro del Pluto. Elige *HW AGC Off*,
*HW AGC Slow* o *HW AGC Fast*. También **Filtro** y **NR** llevan su nombre en el valor. Si está apagado, rige la **Ganancia RF** fija de 0 a
70 dB.

**DSP AGC** es el segundo control. Trabaja en el ordenador, detrás del filtro, y mantiene el audio
con el mismo volumen. La lista está debajo de la ganancia RF y, debajo de ella, el regulador **Ganancia DSP**.
Con *DSP AGC Auto* StyXmtr ajusta la ganancia por sí mismo y el regulador muestra la que usa en ese
momento. Si elige *DSP AGC Off*, vale la ganancia fija que usted ponga
con el regulador, de -20 a 60 dB. StyXmtr empieza con el último valor del control, así que el audio
no da un salto. Con Off, las señales fuertes siguen fuertes y las débiles, débiles. Si llega mucho
más nivel, StyXmtr limita el audio y suena distorsionado. Baje entonces la ganancia. En FM, WFM,
RADE y RADE V2 no hay nada que elegir y la lista está en gris. Los receptores Memory siempre
regulan su nivel por sí mismos. StyXmtr recuerda el ajuste para cada radio.

**Filtro** elige uno de cuatro anchos de filtro por modo (FIL 0 a FIL 3). Con
**Ancho filtro** ajusta el filtro elegido: en SSB y CW de 100 a 3500 Hz, en
AM y FM de 2 a 20 kHz.

**NR** activa la reducción de ruido. El método se llama OM-LSA. Aprende cómo
suena el ruido constante y lo elimina, igual que su oído deja de notar el
zumbido de un ventilador al cabo de un rato. **NR nivel** fija con cuánta
fuerza actúa. En RADE y en los modos de datos permanece apagada, porque ahí
falsearía la señal.

**ANT RX** está en la barra lateral encima de Band y solo aparece si su
Pluto ofrece dos entradas de recepción. Para ello
su firmware tiene que estar en modo `2r2t` (`fw_setenv mode 2r2t` y
reiniciar); un Pluto Plus suele venir así de fábrica. Usted elige *ANT RX1* o
*ANT RX2*. StyXmtr recuerda la elección para cada banda. Con el LNB en RX1 y
la antena de 2 m en RX2, la recepción cambia sola al cambiar de banda. Por la
red solo viaja una entrada a la vez, así que la cantidad de datos no cambia.
Cada cambio pierde unos 20 ms de recepción. El transmisor se elige aparte, con ANT TX al lado (apartado 7.2). ANT RX solo aparece con el modo 2R2T activado (*Ajustes > Radio*, capítulo 10).

**Auto notch** (en la barra lateral) busca pitidos, como una portadora en medio de una
conversación, y los recorta por sí solo.

**Desviación FM** se aplica a la recepción y a la transmisión en N-FM. Elija
*±2,5 kHz* para la canalización de 12,5 kHz que prevé el plan de banda del
DARC, o *±5 kHz* para equipos con canalización de 25 kHz. Si una estación
suena distorsionada o muy baja, a menudo la desviación no coincide.

### 5.6 Sección S-Plot

El gráfico muestra la intensidad de señal de los últimos 1, 5, 15 o 60 minutos,
un valor por segundo. Así puede ver, por ejemplo, si una estación se va
debilitando. La unidad se elige como en la cascada (S, dBm, dBµV), y además están
*S/N* y *Beacon S/N*. A la derecha están el valor actual y el máximo, la media y el
mínimo del periodo. Para S, dBm y dBµV el gráfico necesita la baliza enganchada
como referencia. La curva y el área se ven como el espectro del Bandscope, con
el esquema de colores elegido allí en *Colors*.

**S/N** muestra el historial de la S/R que también aparece en los medidores
(apartado 4.2): cuánto sobresale la señal en el VFO del ruido, en dB. No
necesita una baliza enganchada.

Debajo de la unidad está **Suavizar**. Si lo marca, la curva se calma, porque
cada punto muestra entonces la media de los últimos segundos. Cuántos depende
del periodo: 5 s con 1 min, 10 s con 5 min, 30 s con 15 min y 60 s con 60 min.
El borde derecho sigue siendo el presente. Los valores a la derecha del gráfico
no se suavizan, así que allí sigue viendo los picos y caídas reales.

**Beacon S/N** le ayuda a orientar la parábola. La intensidad de señal no sirve
para eso, porque la baliza es la referencia de S9: con el VFO sobre ella, el
gráfico muestra siempre más o menos S9. Con *Beacon S/N* ve en cambio, en dB,
cuánto sobresale la baliza del ruido de al lado. Ahí entra el ruido del LNB y
del transpondedor, y no necesita calibración. Tampoco hace falta que la baliza
esté enganchada. Basta con que StyXmtr la haya encontrado; hasta entonces verá
un guion. El título indica qué baliza se mide. De fábrica es la central.

Gire la parábola en pasos pequeños y espere un segundo después de cada uno,
que es lo que tarda en llegar un valor nuevo. Solo cuenta si la curva sube o
baja. La cifra en sí es más alta que la S/R de los medidores
(apartado 4.2), porque StyXmtr
mide una franja muy estrecha alrededor de la baliza. Los valores de balizas
distintas no se pueden comparar. StyXmtr registra todas
las unidades a la vez. Si cambia la unidad, el historial aparece enseguida.

### 5.7 Volumen y silenciador

**Volumen** (en la barra lateral *AF*) va de 0 a 200 %. En USB-D, LSB-D, CW-D y CW-R-D el control se detiene en 100 %, porque por encima el limitador mezclaría las señales de datos entre sí. RADE y RADE2 llegan a 200 %, ya que allí el limitador solo recibe la voz ya decodificada. El **Silenciador** (squelch) mantiene callado el
altavoz mientras solo llega ruido. A la izquierda está la lista y a su derecha el
**umbral**:

* **SQL-Off**: el silenciador está desactivado y se oye todo.
* **SQL-Level**: abre en cuanto la señal supera el umbral.
* **SQL-Level&Voice**: abre solo cuando la señal supera el umbral y alguien habla. Una
  portadora o el ruido siguen en silencio.

Mientras el silenciador está activo, la lista aparece resaltada en color. El
umbral va de 0 a 100 % y fija lo clara que debe ser la señal. Actúa con SQL-Level y
con SQL-Level&Voice. Con SQL-Level&Voice, 0 % significa que decide solo la detección de voz.

### 5.8 Sección Transcription

Transcription escribe lo que se dice y lo muestra en una ventana propia. Si lo
desea, bajo cada línea aparece la traducción al alemán o al inglés. Así puede
seguir un QSO en francés o en italiano sin saber el idioma.

**Nota:** Transcription es experimental. El texto puede ser erróneo, sobre todo
con señales débiles y con indicativos. La traducción la hace una máquina, y a
veces se le escapa el sentido. Cuente también con que el comportamiento y el
manejo cambien en próximas versiones.

La función está pensada para QO-100. Existe en los dos layouts, pero no en la
Raspberry Pi. Allí falta potencia de cálculo: incluso el modelo pequeño apenas
da abasto y la Pi se frena por el calor. Por eso, en la Pi la sección solo
muestra un aviso. Arriba la
sección tiene la tecla y tres selectores:

* **Transcription** enciende el reconocimiento y abre la ventana. Un segundo
  clic apaga ambos, igual que cerrar la ventana.
* **Modelo**: *Turbo* reconoce mejor, también dialectos. *Small* es más pequeño
  y calcula más rápido, pero comete más errores. De fábrica viene Turbo.
* **Idioma**: deje aquí *Auto*. Así StyXmtr reconoce en cada pasada qué idioma
  se habla. Si fija un idioma y llega otro, el modelo lo traduce a escondidas,
  y mal.
* **Traducir**: *Off*, *German* o *English*. Si el texto ya está en el idioma
  de destino, no hay traducción.

Debajo siguen el botón **Save text** y la casilla **Own TX** (ver más abajo). Con Save text encendido, StyXmtr escribe cada línea
al momento en un archivo de texto en la carpeta de las grabaciones. Se llama
como una grabación, pero termina en `.txt`, por ejemplo
`20261213_092600UTC_10489850kHz.txt`. Al lado pone qué está pasando:
*Cargando el modelo …*, luego por ejemplo
*en marcha · 0,65 × tiempo real · Idioma: German*. El número dice cuánto
tiempo necesita StyXmtr para un segundo de sonido. Si pasa de 1 o la línea
dice *no da abasto*, elija Small.

![La ventana Transcripción. Bajo cada línea está la traducción, los indicativos van en negrita.](images/es/transcription.png)

**La ventana** muestra una línea por pasada: hora en UTC, frecuencia en kHz, el
idioma reconocido y el texto. La línea más nueva está abajo. Los indicativos
van en negrita, también si se deletrearon: «Delta Lima One Echo Golf Lima» se
convierte en DL1EGL. Los localizadores igual:
«Juliet Oscar 31 India Echo» se convierte en JO31IE. La traducción está en la línea de debajo, algo más clara.
Si cambia la frecuencia en más de 1 kHz, una raya con la nueva frecuencia
separa las líneas. **Copy** pasa todo como texto al portapapeles, **Clear**
vacía la ventana.

De fábrica StyXmtr no transcribe su propia emisión. Mientras el PTT está
pulsado, el reconocimiento descansa. Pero en QO-100 usted se oye a sí mismo de
vuelta del satélite. Si marca la casilla **Own TX**, StyXmtr transcribe también su
pasada tal como vuelve del satélite. Esas líneas llevan *TX* delante del
idioma, por ejemplo *TX ES*. Así ve lo bien que se le entiende. En las demás
bandas no vuelve nada mientras transmite, allí la tecla no tiene efecto.

**Descargar los modelos.** Los modelos son demasiado grandes para el instalador.
Por eso, la primera vez que lo enciende, la sección pregunta antes. Indica
cuántos MB faltan, de dónde vienen y a qué carpeta van. Con **Download**
StyXmtr los descarga, una barra muestra el avance y **Cancel** interrumpe.
Después se abre la ventana. La primera vez que elige una traducción, la sección
pregunta del mismo modo. Los tamaños:

| Qué | Tamaño | Origen |
|---|---|---|
| Modelo Turbo | 575 MB | huggingface.co |
| Modelo Small | 191 MB | huggingface.co |
| Traducción al alemán | 717 MB | github.com |
| Traducción al inglés | 753 MB | github.com |

Después, los modelos están en la carpeta `StyXmtr/Modelle` de su carpeta de
usuario. StyXmtr comprueba cada archivo con una suma de control antes de
usarlo. La descarga es la única vez que Transcription sale a internet. El
reconocimiento y la traducción los calcula su propio ordenador, y nada de ello
sale de él.

StyXmtr traduce del alemán, inglés, francés, italiano, español y neerlandés. Al
alemán, el neerlandés pasa por el inglés, lo que cuesta algo de precisión.
Transcription reconoce más idiomas de los que traduce. Una línea en otro idioma
queda entonces sin traducción, y la línea de estado dice por qué.


### 5.9 Sección CW Decoder

El CW Decoder escribe como texto el CW recibido. Trabaja en su ordenador y no
necesita internet, ni un segundo programa, ni un cable virtual. Tampoco hay nada que
descargar: el modelo de reconocimiento ya viene dentro de StyXmtr.

**Nota:** El CW Decoder es experimental. El texto puede ser erróneo, sobre todo con
señales débiles y manipulación manual irregular. Compruebe de oído un indicativo antes
de anotarlo en el log.

![La sección CW Decoder. Los indicativos van en negrita, el texto gris del final aún puede cambiar.](images/es/cw_decoder.png)

Así se usa:

1. Ponga CW, CW-R, CW-D o CW-R-D. En otros modos el decodificador no lee, y la sección
   lo indica.
2. Abra la sección con el botón **CW Decoder** y pulse dentro la tecla **CW Decoder**.
   Un segundo clic lo apaga. Después de cada arranque de StyXmtr está apagado.
3. Sintonice la estación como suele escuchar CW. No hace falta acertar el tono con
   exactitud. El decodificador lo busca solo y lo sigue si se desplaza despacio.

Junto a la tecla se ve lo que ocurre:

| Indicación | Significado |
|---|---|
| *busca un tono* | Está en marcha, pero no oye manipulación. |
| *tono en 612 Hz* | Esta es la estación que está leyendo. |
| *en pausa, emisión propia* | Usted transmite, mientras tanto descansa. |
| *3 s perdidos, el ordenador no da abasto* | El ordenador está sobrecargado, falta un trozo de texto. |

**El texto** aparece en la propia sección, precedido de la hora en UTC y la frecuencia
en kHz. La línea más nueva está abajo. Lo que parece un indicativo va en
negrita. El final de la línea en curso es gris, porque aún puede cambiar. Al cabo de
dos o tres segundos queda fijo. Una línea nueva empieza tras una pausa, con otra
estación, después de su propia emisión y cuando cambia la frecuencia más de 50 Hz.
StyXmtr divide los pases muy largos a los 300 caracteres. Si se desplaza hacia arriba,
la lista se queda ahí. Vuelve a avanzar en cuanto llega abajo del todo. **Copy** pone todo como texto en el portapapeles, **Clear** vacía la lista. StyXmtr
guarda las últimas 500 líneas, pero solo hasta que lo cierre.

Si cierra la sección, el decodificador sigue leyendo en segundo plano. Encontrará el
texto cuando vuelva a abrirla. Para apagarlo, pulse la tecla **CW Decoder** dentro de la
sección.

**Varias estaciones en el filtro.** El decodificador lee solo una cada vez. Toma el
tono manipulado más fuerte y prefiere los tonos cercanos a su tono de CW, de fábrica
600 Hz. Una portadora continua la ignora. Si lee la estación equivocada, sintonice la
que quiere en su tono de CW o elija un filtro más estrecho.

**Lo que sabe y lo que no.** Conoce las letras de la A a la Z, las cifras y el punto, la
coma, la barra y el signo de interrogación. No conoce las diéresis ni los signos de
servicio como SK. En nuestras pruebas con señales generadas de 16 a 30 WPM leyó casi
sin errores hasta unos 8 dB por debajo del ruido, medido en 2,5 kHz de ancho de banda.
A 12 dB por debajo del ruido ya fallaba uno de cada cuatro caracteres. Con
manipulación manual y en una banda llena, cuente con más errores. A menudo los
caracteres son correctos, pero los espacios entre palabras no.

El decodificador no escribe su propia emisión. Vuelve a leer un segundo después de
soltar el PTT, para que en QO-100 tampoco entre en el texto su eco del satélite. Lee
siempre la recepción principal, también mientras escucha un receptor de memoria.


## 6. VFO, bandas y memorias

### 6.1 La indicación de frecuencia

La indicación grande muestra la frecuencia de recepción. Delante aparece qué VFO está activo, **VFO A** o **VFO B**. Con Split activado, detrás aparece **RX**: el VFO mostrado recibe y el otro transmite. En cuanto transmita en Split, la indicación pasa al VFO que transmite y muestra su frecuencia con **TX**. Mientras tanto no se puede sintonizar. Con la rueda del
ratón sobre una cifra sintoniza exactamente esa posición. Un clic en una cifra
convierte su posición en el paso de sintonía para la rueda sobre la cascada, y
queda subrayada. La indicación cuenta en kHz y escribe la unidad detrás. Las tres cifras tras la coma son los hercios, y un espacio separa los grupos de tres delante: `10 489 750,000 kHz`. Debajo se ve en MHz en qué frecuencia transmite, y en QO-100
también el enlace ascendente. Si hay un conversor TX introducido, detrás figura también la frecuencia en la que transmite el propio Pluto. En esta línea también los decimales van en grupos de tres: `10 489,750 000 MHz`. El pie de la ventana también muestra la frecuencia en MHz, con seis decimales.

Un clic en la mitad superior de una cifra sube la frecuencia en esa
posición, un clic en la mitad inferior la baja. La posición pasa a ser
también el paso de sintonía.

Si mantiene pulsado el botón del ratón sobre la indicación, al cabo de casi
un segundo se abre un teclado numérico. En el campo ya está la frecuencia del
VFO, marcada en azul. Si empieza a teclear, la primera cifra sustituye la
frecuencia marcada. Para cambiarla, haga clic en el punto que quiera cambiar o
llegue a él con las flechas. Las cifras nuevas entran en el cursor, **⌫** borra
la cifra anterior y Supr la siguiente. **MHz**, **kHz** y **Hz** eligen la
unidad, también antes de la primera cifra. StyXmtr convierte el número del
campo, así que la frecuencia no cambia. Solo **Intro**, abajo a la derecha, o
la tecla Intro del ordenador la aplican. Así, 144,3 en **MHz** e **Intro**
sintoniza 144,300 MHz. La unidad elegida aparece en la tecla Intro, y StyXmtr
la recuerda para la próxima vez, junto con la unidad que hay al lado del campo
de frecuencia del grupo VFO. Ctrl+C pone lo marcado en el portapapeles o,
si no hay nada marcado, toda la entrada. Ctrl+V inserta en el cursor una
frecuencia del portapapeles; en el Mac use Cmd+C y Cmd+V. Los espacios no
molestan, el punto y la coma valen como separador decimal y, si detrás hay una
unidad, StyXmtr la elige también. Con el ratón, use el botón derecho en el
campo: se abre un menú con **Cortar**, **Copiar**, **Pegar** y
**Seleccionar todo**. **C** borra
toda la entrada, y Esc o **Cancelar** cierran el teclado. Puede arrastrar el
teclado con el ratón por su barra de título. La próxima vez se abre de nuevo
en el centro. Si la frecuencia queda fuera de lo que StyXmtr puede recibir, el
teclado sigue abierto y lo indica.

Las flechas también sintonizan. **Izquierda** y **derecha** mueven el subrayado
una posición, **arriba** y **abajo** cambian la frecuencia exactamente en ese
paso. Funciona mientras ningún campo, control deslizante o lista necesite las
teclas. Tras Intro en el campo de frecuencia o un clic en una cifra, vuelven a
ser de la indicación.

Si sintoniza en pasos de 100 Hz o más finos, StyXmtr muestra arriba a la izquierda una vista fina, a la misma altura
y del mismo tamaño que los instrumentos de la derecha. Enseña la FI alrededor
del VFO, arriba como espectro y abajo como cascada, mitad y mitad. La línea roja es el VFO, las líneas discontinuas son
los bordes del filtro. El tramo empieza en el VFO y abarca el filtro ajustado, de FIL0 a FIL3, hasta su borde exterior. En USB muestra justo la banda de paso por encima del VFO, en LSB la de debajo, y arriba a la izquierda pone entonces algo como «0 … +2,80 kHz». Si el filtro queda a ambos lados del VFO, como en CW, AM o FM, va de borde a borde del filtro. Si elige otro filtro, el tramo se adapta al momento. El nivel de referencia, el rango y el reparto entre espectro y cascada se ajustan en *Ajustes > Apariencia > Vista fina*; de fábrica 0 dB, 60 dB y mitad y mitad. En WFM no hay vista fina. Un clic en la vista fina sintoniza
allí con 10 Hz de precisión, y la rueda del ratón encima sigue sintonizando.
Diez segundos después del último paso de sintonía desaparece sola. Da igual
con qué sintonice: rueda del ratón sobre el bandscope, indicación grande de
frecuencia, flechas, un control MIDI o la consola Logitech.

En *Ajustes > Apariencia* la vista fina tiene su propio encabezado, **Vista fina**. Si no la necesita, quite allí la marca de **Mostrar al sintonizar**. De fábrica está marcada. Debajo ajusta **Nivel ref.** (−40 a +40 dB), **Rango** (20 a 120 dB) y **Reparto espectro | cascada** (15 a 85 %). En cuanto mueve uno de los tres ajustes, StyXmtr muestra la vista fina en el bandscope, también sin la marca, y así ve el efecto enseguida. Tras 10 s sin otro cambio desaparece de nuevo. Para ello el Pluto tiene que estar conectado. La marca y los tres ajustes no pertenecen a ningún layout y se pueden cambiar siempre, también en un layout estándar.

**Líneas guía para los modos digitales:** Aquí ve de un vistazo si una señal
digital está en su sitio. Para ello la vista fina muestra dos líneas
discontinuas: ahí deben quedar los dos bordes de la señal. La franja de color
alrededor de cada línea indica cuánto puede desviarse. Sintonice de modo que
ambos bordes queden en sus franjas y el decodificador podrá captar la señal. Por
supuesto, también tiene que ser lo bastante fuerte.

StyXmtr solo muestra las líneas que corresponden en cada momento:

* en los modos **RADE** y **RADE V2**, las de ese modo,
* en USB-D y LSB-D, las de **HamDRM** o **ALT-Modem** mientras su panel está
  abierto. Con los dos abiertos ve las líneas de ambos.

| Modo | Señal en el audio | Desviación permitida |
|---|---|---|
| RADE V1 | 720 a 2230 Hz | ±50 Hz |
| RADE V2 | 1040 a 1950 Hz | ±30 Hz, con *AFC* ±85 Hz |
| HamDRM | 350 a 2830 Hz | ±140 Hz |
| ALT-Modem | 290 a 2810 Hz | ±320 Hz |

La vista fina solo muestra lo que deja pasar el filtro. Con FIL 0, que StyXmtr
pone al cambiar a USB-D o LSB-D, cabe todo. Con un filtro más estrecho puede
faltar la línea superior.

En HamDRM, guíese por el borde inferior. Está siempre casi en el mismo sitio,
mientras que una señal más estrecha termina arriba hasta 350 Hz antes.

### 6.2 VFO A y B, RIT y XIT

**VFO A** y **VFO B** cambian entre dos frecuencias. **A = B** copia A en B,
**B = A** al revés, **A ⇄ B** intercambia ambos. Los VFO pueden estar en
bandas distintas. **Split** escucha en un VFO y transmite en el otro.

**RIT** desplaza solo la recepción, hasta ±2500 Hz en pasos de 10 Hz. Con él
recupera una estación sin abandonar su frecuencia de transmisión. En QO-100
es lo habitual, porque el LNB de la otra estación se desplaza con su
temperatura. **XIT** desplaza del mismo modo solo la transmisión. Un clic
activa o desactiva RIT o XIT, una pulsación larga pone el desplazamiento a
0 Hz.

### 6.3 Auto-VFO y Auto-RIT

Ambos existen en USB y LSB en QO-100.

**Auto-VFO** lleva el VFO una vez a la portadora de la otra estación.
Sintonice aproximadamente una señal de voz y pulse el botón. StyXmtr evalúa al
instante los últimos cinco segundos de recepción y, si hace falta, escucha
hasta 15 segundos más. Cuando el resultado es claro, el VFO salta y el
transmisor lo sigue. Sin un resultado claro, el VFO se queda donde está. La
indicación dice entonces *ambiguo* o *sin voz*.

**Auto-RIT** activa el RIT y va corrigiendo el desplazamiento mientras la
otra estación habla. El transmisor permanece en el VFO. Si lleva el VFO a otra
estación, Auto-RIT empieza de nuevo allí.

### 6.4 Sección Memory

Las teclas de memoria **M1**, **M2**, etc. guardan frecuencia, modo, filtro, NR y SQL. Una
tecla ocupada muestra su frecuencia, y la cascada muestra una marca con una
línea en ese punto. Un clic en una tecla ocupada sintoniza allí y deja filtro, NR y SQL como estaban al guardar.

Para guardar, mantenga pulsada la tecla alrededor de un segundo. Si ya estaba ocupada, StyXmtr
la sobrescribe. Una pulsación corta en **Clr** seguida de una tecla borra solo esa tecla.
Si mantiene pulsado **Clr** alrededor de un segundo, StyXmtr borra todas las
memorias. Con **+** y **−**
fija cuántas teclas hay, de 8 a 50.

#### Receptores Memory

Un receptor Memory le permite vigilar y escuchar una frecuencia mientras el VFO está en otro sitio. Los ocho receptores MR1 a MR8 están en la columna del borde izquierdo de la ventana principal, bajo el encabezado «Receptores Memory». Tienen su propia memoria y no tienen nada que ver con las teclas de memoria M1, M2, etc. En **Ajustes > Apariencia** puede ponerlos también en la columna derecha (sección 10, orden de las columnas).

![Dos receptores Memory: MR1 en la baliza CW inferior, MR2 en la baliza central. Ahora se oye MR2, por eso su botón del altavoz está en verde.](images/es/memory_rx.png)

Para ocupar un receptor, sintonice el VFO y mantenga pulsado cerca de un segundo el botón **MR1** (hasta **MR8**) del receptor que desee. StyXmtr guarda en él la frecuencia, el modo, el filtro, el NR y el SQL y lo enciende. El SQL guardado vale entonces también para el audio de este receptor. Lo que hubiera guardado antes se sobrescribe. De arriba abajo, cada receptor muestra:

- mientras está encendido, un pequeño Bandscope: espectro y cascada ±3 kHz alrededor de su frecuencia, como la mitad izquierda de la sección Detalle, con el filtro. Para ello StyXmtr calcula un receptor propio, y la recepción principal no se entera de nada. El nivel de referencia, el rango y el reparto se ajustan para todos los receptores a la vez en *Ajustes > Apariencia > Receptores Memory*; los reguladores del Bandscope grande no les afectan. Los colores, el suavizado y Levels vienen del Bandscope grande. El Bandscope mide siempre 85 píxeles de alto. Si no caben todos los receptores en la ventana, la columna se desplaza con la ventana.
- una fila de tres botones. A la izquierda del todo, el botón ancho **MR1**. Si hay una frecuencia guardada, aparece en el botón. Un clic apaga el receptor y lo vuelve a encender, y sus datos se conservan. Una pulsación larga guarda de nuevo el VFO. Deje el ratón sobre el botón para ver el modo, el filtro, el NR y el SQL. El botón del altavoz fija su audio, más sobre ello en «Escuchar». A la derecha, **MR > VFO** sintoniza el VFO en el receptor, y vuelve a oír la recepción principal.

Si necesita menos receptores, elija un número menor en **Ajustes > Apariencia**, en **Número de receptores Memory**. La columna muestra entonces solo de MR1 hasta ese número. Los receptores ocultos descansan, pero conservan su frecuencia y sus ajustes, y vuelven en cuanto sube el número.

Cada receptor encendido cuesta algo de potencia de cálculo, en un PC con Windows corriente unos 3 % de un núcleo de CPU. Uno apagado no cuesta nada, aunque guarde todavía una frecuencia. Mientras no escucha un receptor, StyXmtr solo calcula su valor S, la S/N y el Bandscope. El audio con demodulador y NR lo calcula solo cuando usted escucha o cuando el receptor suena en un cable de audio o por TCI. Si su ordenador va justo, apague los receptores que no necesite en ese momento.

La columna se desplaza con el resto de la ventana principal mediante su barra de desplazamiento; no tiene una propia. Un clic en el encabezado «Receptores Memory» pliega los receptores. Si necesita el espacio, pliegue toda la columna con el botón **<** a la izquierda sobre el Bandscope. Si los receptores están a la derecha, es el botón de la derecha sobre el Bandscope. En ambos casos los receptores siguen funcionando y vuelve a oír la recepción principal. Con **>** despliega la columna de nuevo, y también al guardar un receptor por MIDI o la consola. Mientras la columna está desplegada, la ventana principal es 297 píxeles más ancha, así todo lo demás conserva su espacio habitual.

**Escuchar:** Mientras el puntero está sobre un receptor encendido, lo oye en lugar de la recepción principal, y su botón del altavoz se pone verde. Si aparta el ratón, vuelve la recepción principal. Con el botón del altavoz fija el audio aunque el ratón siga moviéndose. Un segundo clic lo libera, y el botón del altavoz de otro receptor toma el relevo. En una pantalla táctil basta con tocar el botón del altavoz. El volumen y AF Mute funcionan como en la recepción principal.

En los modos de datos (USB-D, LSB-D, CW-D, CW-R-D) siempre oye la recepción principal. Así WSJT-X nunca recibe el audio equivocado. Recording y Transcription también toman siempre la recepción principal.

**Límites:** Un receptor solo oye lo que el Pluto ya recibe de todos modos. A 1,344 MS/s son unos ±537 kHz alrededor del centro del rango de recepción, a 0,768 MS/s unos ±307 kHz. Todo el transpondedor de banda estrecha cabe en ambos casos. Si la frecuencia queda fuera, por ejemplo en otra banda, el Bandscope muestra «Offset del VFO demasiado grande». Cuando el VFO vuelve, sigue funcionando solo. En una banda directa el receptor descansa al transmitir, como la recepción principal. WFM no existe en el receptor Memory, y con RADE ve la señal pero no oye nada.

**Si aparece «Offset del VFO demasiado grande»:** La radio solo recibe un trozo de la banda a la vez, como una ventana por la que se mira a la calle. Esa ventana se mueve con el VFO. Un receptor Memory, en cambio, se queda en su frecuencia. Si aleja demasiado el VFO, esa frecuencia ya no está en la ventana y aparece el mensaje. No hay nada estropeado, y la frecuencia guardada se conserva.

Hasta dónde llega depende de la frecuencia de muestreo:

| Frecuencia de muestreo | Anchura de la ventana | Distancia entre VFO y MR |
|---|---|---|
| 0,768 MS/s | 610 kHz | hasta 460 kHz |
| 1,344 MS/s | 1080 kHz | hasta 810 kHz |
| 2,304 MS/s | 1840 kHz | hasta 1380 kHz |
| 3,072 MS/s | 2460 kHz | hasta 1840 kHz |

Hasta esa distancia el receptor Memory recibe con seguridad, esté por encima o por debajo del VFO. StyXmtr coloca la ventana de modo que quepan el VFO y el receptor Memory. Si hay varios receptores Memory encendidos, tienen que caber junto con el VFO en una sola ventana; si no, alguno queda fuera. Al transmitir y durante una grabación I/Q, StyXmtr no mueve la ventana solo por un receptor Memory.

Acerque de nuevo el VFO a la frecuencia del receptor Memory y este seguirá recibiendo solo. Si necesita más distancia de forma permanente, elija una **Frecuencia de muestreo** más alta (capítulo 10). Un RTL-SDR llega como máximo a 2,304 MS/s.

**Cable de audio propio:** Cada receptor Memory puede pasar además su audio a otro programa, por ejemplo a un segundo decodificador. En **Ajustes > Apariencia > Receptores Memory**, elija en **Cable de audio virtual** un cable virtual (por ejemplo VB-Cable) para MR1, MR2, etc., y ponga el mismo cable como entrada en el otro programa. El receptor suena allí mientras está encendido. El botón del altavoz, el volumen y AF Mute no cambian nada: el cable recibe siempre el audio completo. También sigue funcionando en los modos de datos. Dé a cada receptor su propio cable; si no, los audios se mezclan. Si falta el cable elegido, el receptor queda allí en silencio y no pasa al altavoz.

**Puerto TCI propio:** En lugar de un cable, un receptor Memory también puede usar TCI, por ejemplo para un segundo WSJT-X junto a la recepción principal. En **Ajustes > Apariencia > Receptores Memory**, marque el receptor en **Servidor TCI**. De fábrica, MR1 tiene el puerto 50011, MR2 el 50012, y así hasta el 50018. En WSJT-X elija *TCI Client RX1* como en la recepción principal, pero ponga el puerto de este receptor, por ejemplo `127.0.0.1:50011`. Cada WSJT-X adicional necesita su propia instancia (opción de inicio `--rig-name`).

El programa recibe el audio y el S-meter de este receptor y puede sintonizarlo: frecuencia, modo, ancho del filtro, NR y squelch. Lo que ajusta queda en el receptor Memory y **sustituye los valores guardados**. El VFO se queda donde está. Por este puerto no se puede transmitir, tampoco con TX Tune, y los datos I/Q solo están en el servidor TCI de *Interfaces*. El receptor debe tener una frecuencia y estar encendido; si no, el puerto indica un equipo apagado. El botón del altavoz, el volumen y AF Mute no cambian el audio. Si suena demasiado bajo o alto, use el **Nivel RX** de *Interfaces*, que vale para todos los puertos TCI.

StyXmtr recuerda los ocho receptores y vuelve a encender en el siguiente inicio los que estaban encendidos. Todo esto funciona también cuando el Pluto está en la Pi y StyXmtr se conecta por la red. El audio de cada receptor que escucha o que suena en un cable de audio o por TCI cuesta entonces unos 96 kB/s más.

### 6.5 Bandas

![En 2 m no hay baliza. La escala usa S9 = −93 dBm según la IARU Región 1.](images/es/main_2m.png)

La lista **Banda** salta a **QO-100** o a 2 m, 70 cm, 23 cm y 13 cm. En
QO-100, StyXmtr vuelve a la última frecuencia que usó allí.

En las bandas directas, la frecuencia mostrada es la frecuencia en la antena,
sin LNB y sin transpondedor. La corrección por baliza descansa allí. El Pluto
tiene una mancha parásita en el centro de su ventana de recepción, la llamada
componente continua, como una mota de polvo en el centro del objetivo de una
cámara. Por eso StyXmtr coloca la ventana de forma que esa mancha no caiga en
su frecuencia, y la desplaza en cuanto usted se sale por el borde.

Fuera de las bandas de aficionado, StyXmtr solo recibe. Entonces aparece
*solo recepción*.

Los conversores y el LNB se introducen en *Ajustes > Radio*
(capítulo 10).


## 7. Transmitir

El botón PTT de la barra lateral pasa a transmisión y vuelve. La tecla **^**
a la izquierda del 1 (en un teclado alemán) hace lo mismo: una pulsación pasa
a transmisión, la siguiente vuelve a recepción. No escribe ningún carácter.
Funciona en Windows y en el Mac.

USB, LSB y RADE se pueden transmitir en todas partes donde se permita
transmitir. StyXmtr envía **CW** solo en las bandas directas, como portadora
manipulada. El PTT se mantiene 0,8 segundos tras soltar, para que ningún relé
golpetee entre dos caracteres. En QO-100, en CW solo existe la ayuda de
sintonía. También **AM** y **N-FM** funcionan solo en las bandas directas,
porque el transpondedor de banda estrecha admite como máximo 2,7 kHz de ancho
de banda. **WFM** es solo de recepción.

Cada emisión termina como muy tarde con el temporizador PTT, de fábrica tras
5 minutos seguidos. Vale igual para el botón, la tecla **^**, VOX, pedal, MIDI
y consola (sección 10). La barra **PTT** de los medidores muestra cuánto tiempo
queda (sección 4.2).

Aun así, CW en QO-100 funciona con un programa de CW en los modos **CW-D** y
**CW-R-D** (apartado 9.6). StyXmtr transmite entonces el tono del programa
como en USB-D.

**Símplex en las bandas directas:** En 2 m, 70 cm, 23 cm y 13 cm, el receptor
solo oiría su propia señal mientras transmite. Por eso StyXmtr lo silencia por
completo allí mientras transmite y detiene la cascada. Después de soltar, la recepción sigue en silencio cerca de medio segundo, hasta que el Pluto ha enviado todo. Luego audio y cascada continúan.

En QO-100 se mantiene el dúplex, salvo que la radio esté en *Simplex* (sección 3.1): se oye a sí mismo a través del satélite.
Cuánto debe bajar ese audio lo ajusta con *Silenciar RX en TX*.

### 7.1 Sección Tune

Tres títulos ordenan la sección: *Potencia de sintonía* sobre la potencia
TX-Tune, *Señales de prueba* sobre los botones de señal y *Calibración del
offset TX de QO-100* sobre **QTOC**. QTOC significa QO-100 TX Offset
Calibration. Este grupo solo aparece cuando está elegida la banda de 13 cm/3 cm.

A la izquierda, **Potencia TX-Tune** fija la potencia, y al lado se ve
enseguida cuántos dBm resultan. A la derecha, las señales están en tres
columnas. En la primera está **Sine** (seno, 1000 Hz). La segunda columna tiene
**Two-tone** (700 y 1900 Hz) y **Pulsed tone** (tono pulsado, 1000 Hz, 100 ms
encendido, 400 ms apagado), la tercera **Noise** (ruido, 0 a 3000 Hz) y
**Speech noise** (ruido de voz). En una cuarta columna están **QTOC**
y **Apply offset** para la calibración TX que se describe más abajo.

El ruido es blanco: hasta 3000 Hz todas las frecuencias tienen la misma
fuerza. El ruido de voz tiene el espectro medio de una voz. Por debajo de
100 Hz y por encima de 500 Hz cae 6 dB por octava, así que a 2500 Hz queda
unos 12 dB por debajo de 400 Hz. Los dos tienen el mismo valor eficaz, con
picos unos 12 dB por encima. Cargan el amplificador de forma parecida a una voz
comprimida, de media unos 9 dB menos que el seno con la misma potencia
TX-Tune. Para medir la linealidad, el de dos tonos sigue siendo la señal
adecuada.

Como en QTOC, una señal de prueba solo sale en una frecuencia libre. Tras la
pulsación, StyXmtr escucha 2 segundos el canal que ocuparía la señal: el ancho
del modo en la frecuencia de transmisión, con 250 Hz de margen a cada lado. Si
algún trozo de 500 Hz queda 2 dB o más sobre el ruido, StyXmtr no transmite e
indica el motivo debajo de las teclas. Si no, la señal sale. Si StyXmtr ya está
transmitiendo, por ejemplo con el PTT pulsado, no escucha. La segunda pulsación
en la misma tecla vuelve a recepción, también mientras escucha. Si pulsa otra tecla mientras transmite, solo cambia la
señal, así que nunca sale más de una. La tecla pulsada se ilumina y debajo
de las teclas corre el tiempo restante: a los 90 segundos StyXmtr vuelve solo a recepción.

Si activa el PTT durante Tune, Tune se detiene en el acto. Da igual que use el
botón, la tecla **^**, el pedal, VOX, MIDI, la consola o la tecla CW. Entonces
solo sale su propia señal, nunca las dos a la vez. Esto vale también mientras
StyXmtr aún escucha el canal antes de la señal de prueba.

**PWR** y **Potencia TX-Tune** usan la misma escala: 100 % es la
potencia máxima, 0 % son −37 dBm, justo por encima del umbral a partir del
cual el Pluto transmite. Entre medias, los porcentajes se reparten de forma
uniforme en dB. Si la potencia máxima está en −12 dBm, por ejemplo, 100 % da
exactamente −12 dBm y 50 % da −24,5 dBm.

#### Calibrar el offset TX

Un Pluto sin reloj GPS transmite un poco desplazado de la frecuencia ajustada.
La baliza corrige la recepción, pero no el transmisor. Cuánto se desvía lo mide
StyXmtr por sí mismo: **QTOC** transmite durante algo más de
4 segundos una señal de medida por QO-100 y busca su propio eco en el enlace
descendente.

La señal de medida sale con la potencia de **Tune-PWR**. Baje antes mucho la
Tune-PWR; si no, la señal se distorsiona. La línea junto a **QTOC** también lo
recuerda. Mientras QTOC transmite, *On Air* se enciende en la barra de estado
y la tecla PTT está en rojo.

La señal de medida es una señal PSK ensanchada, de 1500 Hz de ancho, con el
centro 1500 Hz por encima de la frecuencia de transmisión (por debajo en LSB).
Imagínela como un ruido suave con huella dactilar: en la cascada apenas se nota,
pero StyXmtr la reconoce con seguridad. La señal lleva su indicativo y un número
de pasada. Así StyXmtr no confunde el eco con otras estaciones ni con una pasada
anterior, y la evaluación sabe que el eco es el suyo. Su indicativo se introduce
en Ajustes, **Radio**. Si el campo queda vacío, StyXmtr toma el
registrado. Si no hay ninguno, StyXmtr lo pregunta en la misma línea al pulsar
**QTOC** por primera vez: escriba el indicativo, pulse **Start** y empieza la
pasada. El indicativo queda guardado.

Antes de transmitir, StyXmtr comprueba varias cosas. La baliza debe estar
enganchada y el modo debe ser USB o LSB. Si la baliza aún no está enganchada,
**QTOC** no acepta la pulsación y lo indica en la línea de al lado. La
frecuencia de transmisión y el margen de búsqueda (±5 kHz) deben estar en la
parte SSB del plan de banda. También vale el tramo para modos digitales de hasta
2700 Hz de ancho de banda, en el enlace ascendente de 2400,080 a 2400,150 MHz
(descendente de 10489,580 a 10489,650 MHz). La señal de medida ocupa 1500 Hz y
cabe. También debe estar activada la corrección por baliza
(*Ajustes > Radio*); si no, StyXmtr mediría también la deriva del LNB.
Si está desactivada, **QTOC** tampoco acepta la pulsación y lo indica en la
línea de al lado. Si se desactiva durante una pasada, StyXmtr deja de emitir. El
canal debe estar libre; para ello StyXmtr escucha 2 segundos. StyXmtr no vigila
con qué fuerza llega su eco; la potencia depende de usted. Se transmite con la
potencia TX-Tune. Mejor empiece bajo: el eco puede quedar por debajo del ruido.
Al empezar, StyXmtr apaga RIT, Auto-RIT y NR para que no falseen la medida.
La compensación de offset se queda como está: se mide lo que aún falta por
encima de ella. USB pasa a USB-D y LSB a LSB-D, para que la señal de medida
salga sin compresor. Al terminar la pasada, StyXmtr deja el modo, RIT, Auto-RIT y NR
como estaban.

¿A qué distancia de la baliza central (10489,750 MHz) puede usarse QTOC? A su
alrededor están libres de 10489,655 a 10489,740 MHz y de 10489,765 a
10489,845 MHz. Toda la ventana en la que puede caer el eco debe quedar dentro de
uno de ellos. Llega 6 kHz a cada lado del centro de la señal: 5 kHz de margen de
búsqueda y 1 kHz para la mitad del ancho de la señal con algo de holgura. En USB
el centro de la señal está 1,5 kHz por encima del VFO. Por debajo de la baliza,
el VFO puede estar como mucho en 10489,7325 MHz, 17,5 kHz por debajo. Por encima
funciona a partir de 10489,7695 MHz, 19,5 kHz por encima. En LSB el centro de la
señal está 1,5 kHz por debajo del VFO; entonces valen como mucho 10489,7355 MHz
y como mínimo 10489,7725 MHz. Si el VFO está más cerca de la baliza, QTOC no
transmite, y la línea de al lado indica de dónde a dónde llegaría la señal.

XIT sigue encendido durante la medida. Con él puede traer un error de emisión
grande al margen de búsqueda: StyXmtr busca el eco alrededor de la frecuencia
del VFO, pero la señal de medida sale desplazada por el valor de XIT. Si su eco
queda, por ejemplo, 7 kHz demasiado alto, ponga XIT en −2500 Hz. Así cae a
4,5 kHz de la frecuencia del VFO, dentro del margen de búsqueda. La propuesta
ya incluye el desplazamiento de XIT.

Durante la pasada, la línea de al lado dice qué está ocurriendo. Una segunda
pulsación en **QTOC** cancela, y el transmisor queda libre al
instante. PTT, Tune y los cambios de frecuencia quedan bloqueados mientras dura
la calibración.

Al final la línea muestra la desviación medida, la relación señal/ruido C/N0 y
el offset TX propuesto. StyXmtr no aplica nada por sí solo. Solo
**Apply offset** introduce la propuesta como offset TX (Ajustes, Radio), y se aplica al instante. Justo después, StyXmtr inicia por sí solo una
pasada de control con el nuevo offset. Si la desviación se queda en 5 Hz o
menos, la línea se pone verde y el transmisor queda calibrado. Como RIT y XIT se
ajustaron contra el error de emisión anterior, StyXmtr pone ambos
desplazamientos a 0. Solo ahora, antes de la pasada de control, apaga XIT,
porque su desplazamiento ya forma parte del nuevo offset TX. RIT y XIT quedan
apagados después de la pasada de control.

Si StyXmtr no encuentra eco, la línea da el motivo y no hay propuesta. Lo
habitual es que la potencia TX-Tune sea demasiado baja, que el canal esté
ocupado o que la desviación supere 5 kHz. Un eco débil no tiene que llegar sin
errores: StyXmtr compara los 80 bits con lo que envió, y bastan 64 aciertos. Una
señal ajena acierta de media solo 40. Aun así, el Pluto tiene que dar potencia
suficiente. En una estación con Pluto y parábola, StyXmtr leyó el eco sin
problemas entre −12 dBm y 0 dBm de salida. Si una pasada termina sin resultado,
StyXmtr guarda la grabación de recepción en la carpeta StyXmtr/QTOC; se
conservan las diez últimas. Sirven para seguir la pista a un fallo.

A veces QTOC avisa, por ejemplo: «La frecuencia de transmisión se desplazó
durante la medida (5,8 Hz, se permiten 5,0 Hz). Medida descartada, repita
QTOC.» Esa medida se hace sobre el preámbulo. El preámbulo es el comienzo de la señal de
medida, algo más de un segundo de portadora pura. StyXmtr mide su frecuencia en
cada uno de sus cuatro cuartos. Si los cuartos se separan más de 5 Hz, el
transmisor se ha movido durante la medida. Entonces StyXmtr no se fía del
resultado y no propone ningún offset. La causa habitual: un Pluto sin reloj
externo se calienta al transmitir y deriva unos pocos hercios. En una estación
que por lo demás medía bien fueron una vez 2,9 Hz. Pulse **QTOC** otra vez; un
Pluto ya caliente deriva menos. Con una referencia estable, un GPSDO o un reloj
externo, la deriva ni siquiera aparece.

Debajo de **Apply offset** está **QTOC-Decode**. Con la casilla marcada, StyXmtr
lee también las señales de medida QTOC de otras estaciones en la frecuencia
ajustada. Busca donde quedaría una señal emitida desde esa frecuencia, 1500 Hz
por encima (por debajo en LSB), con un margen de ±3 kHz. Cuando StyXmtr reconoce
una trama, el indicativo aparece en verde sobre el bandscope, justo encima de la
frecuencia de emisión (VFO) de la estación, es decir 1500 Hz por debajo del
centro de la señal (por encima en LSB), igual que la marca de FreeDV y las
marcas de memoria. A los 5 segundos desaparece. Un clic sobre él sintoniza la
frecuencia desde la que emitió la estación. Su propio eco también aparece ahí
cuando usted pulsa **QTOC**.

Con otra estación, StyXmtr no sabe de antemano qué lleva la trama. Por eso aquí
solo cuenta una trama con la suma de comprobación correcta, y la señal tiene que
ser algo más fuerte que su propio eco. StyXmtr revisa los últimos 8 segundos
cada 3 segundos, así que el indicativo aparece unos segundos después del final
de la trama. La casilla se recuerda y solo actúa en QO-100. El capítulo
16 describe con exactitud cómo está hecha la señal, para que otros programas
también puedan emitir y leer QTOC.

### 7.2 Sección Transmisión

![La sección Transmisión con sus tres columnas.](images/es/rig_tx.png)

La sección tiene tres columnas. La potencia de transmisión la fija con **PWR**
en la barra lateral, bajo el título Transmit (apartado 4.1).

En la primera columna están los controles que ayudan a que su voz se imponga. El **Compresor** sube las
sílabas bajas y contiene las fuertes. **Compresión** fija su intensidad, de 1
a 10. En la segunda columna, **Recorte** corta además los picos más altos, de 0 a 10 dB. Con
**Recorte en envolvente**, StyXmtr no recorta las muestras individuales sino
el contorno de la señal, y después vuelve a filtrar a su banda lateral. Así su
señal suena más fuerte sin que la distorsión caiga junto a su banda lateral.

La tercera columna da forma al sonido. **TBW** elige el ancho de banda de
transmisión: *WIDE* de 100 a 2900 Hz, *MID* de 300 a 2700 Hz, *NAR* de 500 a
2500 Hz. **Presencia** realza o atenúa los agudos, de −6 a +10 dB. **High-pass**
(paso alto) corta los tonos graves por debajo de 100 a 300 Hz, como el zumbido o
los golpes, o está desactivado.

Si ha configurado un manipulador en *Ajustes > Manipulador CW*, aparece a la
derecha una cuarta columna: **CW WPM** fija la velocidad del manipulador, de 5
a 60 palabras por minuto.

**ANT TX** está en la barra lateral encima de Mode en cuanto su Pluto tiene
dos transmisores (firmware `2r2t`) y la transmisión está habilitada. Usted elige *ANT TX1* o
*ANT TX2*, y StyXmtr recuerda la elección para cada banda, aparte de la antena
de recepción. Solo cambia mientras no transmite. Si al cambiar de banda toca el
otro transmisor, StyXmtr cambia justo antes de la siguiente pulsación. El
transmisor que no está en uso queda cerrado del todo (−89,75 dB). La lectura de
potencia está calibrada para TX1; conviene medir una vez si TX2 entrega lo
mismo. También esto requiere el modo 2R2T.

### 7.3 Sección Audio

Esta sección es una pequeña mesa de mezclas para su micrófono.

A la izquierda está el **Micrófono** con su medidor de nivel. **+20 dB** ayuda
a los micrófonos poco sensibles, y la **Ganancia** de al lado va de −20 a
+30 dB.

Al lado está el **Ecualizador** con un corte de graves y once bandas de
±12 dB cada una, entre el micrófono y el transmisor. Guarda sus ajustes como
**preset** con un nombre, los recupera o los borra. El preset *Flat* pone
todas las bandas a 0 dB y no se puede sobrescribir. La lista muestra el preset que
rige en ese momento, también tras reiniciar. Si después mueve un control,
vuelve a aparecer «– Preset –».

El control **Low**, a la izquierda del ecualizador, es el corte de graves,
un filtro suave contra golpes y retumbos de 50 a 300 Hz (50 significa
apagado). Se parece a **High-pass** de la sección Transmisión, pero está en otro
lugar. Low actúa al principio del camino del micrófono, antes de la ganancia y
del VOX. Así, los pasos, los golpes en la mesa o el zumbido ya no activan el
VOX, y Monitor y Recording también oyen el corte de graves. Low pertenece al
juego AF, de modo que cada micrófono tiene su propio valor. El high-pass está
más tarde, en la cadena de transmisión antes del compresor, y corta de forma
pronunciada. Para lo que transmite suele bastar por sí solo: con high-pass a
150 Hz y TBW *MID* desde 300 Hz, un Low por debajo de 300 Hz apenas cambia la
señal transmitida. Las bandas de 100 a 280 Hz no cortan nada; solo suben o
bajan su zona.

A la derecha de la lista de presets está **Monitor**. Con él oye su micrófono
en la salida de audio tal como saldría: tras Mic NR, ecualizador y ganancia.
Así ajusta el ecualizador sin salir al aire. Use auriculares, si no el altavoz
se acopla al micrófono. El volumen AF también vale para el monitor. Tras cada
arranque está apagado.

A la derecha del ecualizador está el **VOX**. Pasa a transmisión por sí solo cuando habla, así
que no necesita tecla. **Umbral** fija a partir de qué nivel ocurre (−70 a
0 dBFS). **Retardo** mantiene el PTT hasta 2 segundos tras el último sonido,
para que no caiga en pausas breves. **Anti-VOX** evita que la otra estación,
saliendo por el altavoz, dispare el VOX. Para ello, StyXmtr compara lo que
entra en el micrófono con lo que sale por el altavoz. Cuanto más alto ponga el
anti-VOX (0 a 100 %), más claramente tiene que destacar su voz sobre el audio
de recepción. 0 lo desactiva.

Más a la derecha están los botones **RX Mute**, **Roger beep** y **CW ID**. Los tres los aporta StyXmtr, no el Pluto. **RX Mute** baja la recepción en QO-100 mientras transmite, y **Prof. mute** fija cuánto: 100 % significa silencio. En las bandas directas la recepción queda totalmente en silencio al transmitir de todos modos. **Roger beep** añade un breve tono Quindar al soltar el PTT, en USB y LSB, y **Nivel beep** ajusta su volumen, de −60 a 0 dB (por defecto −10 dB). **CW ID** envía en su lugar su propio indicativo en Morse, como tono de 650 Hz y a la velocidad fijada en *Manipulador CW* como WPM. El indicativo viene de *Ajustes > Radio*; sin indicativo el botón queda gris. La CW ID tiene su propio **Nivel ID**. El PTT sigue pulsado hasta que sale el indicativo, algo más de tres segundos para seis caracteres a 20 WPM. Si vuelve a pulsar el PTT antes, StyXmtr corta la CW ID. Mientras el Roger beep o la CW ID siguen saliendo después de soltar, el botón PTT pone **PTT Roger-Peep** o **PTT CW-ID**. Después vuelve a poner **PTT**. Solo vale un tipo a la vez: si activa **CW ID**, **Roger beep** se apaga, y al revés. Cada control está debajo de su botón. Con VOX no hay roger beep ni CW ID.

Todo lo de esta sección pertenece al juego AF activo (apartado 4.1): +20 dB,
ganancia, ecualizador con corte de graves y preset, VOX con umbral, retardo y
anti-VOX, RX-Mute con su profundidad y Roger-Peep y CW-ID,
cada uno con su nivel. El título indica
qué juego rige, por ejemplo *Audio (juego AF 1)*. Al cambiar, StyXmtr guarda los
valores con el juego anterior y recupera los del nuevo. Un juego que nunca ha
usado empieza con los valores que rigen en ese momento.

Altavoz y micrófono de ambos juegos se eligen en *Ajustes > Audio*.

### 7.4 Ajustes que se recuerdan

StyXmtr recuerda casi todo para el siguiente arranque: frecuencia, modo,
recepción, transmisión, micrófono, VOX, ecualizador, secciones abiertas y la
posición de la ventana. Solo AF Mute, Mic Mute y la ayuda de sintonía vuelven
a estar desactivados tras el arranque. Tampoco recuerda RADE: si lo cierra en RADE o RADE V2, la próxima vez arranca en USB.

### 7.5 Sección Voice-Keyer

El voice-keyer tiene ocho memorias, M1 a M8. Con **●** graba, hasta 30
segundos, y un segundo clic termina la grabación. Un clic en la memoria la
transmite de inmediato. Con **Repetir** se reproduce una y otra vez, con una
**Pausa** de 1 a 120 segundos entre medias. Un clic durante la transmisión la
interrumpe.

El voice-keyer graba la señal de audio tal como la entrega el PC. StyXmtr no
la procesa por el camino: ni +20 dB, ni la ganancia, ni el ecualizador actúan
sobre la grabación. Solo al transmitir ocupa el lugar del micrófono y pasa por
los mismos ajustes que su voz. Así, si más adelante cambia el ecualizador,
también las grabaciones guardadas suenan distinto, sin que tenga que volver a
grabarlas.

Las grabaciones se guardan como `m1.wav` a `m8.wav` en la carpeta
`VoiceKeyer` junto a `StyXmtr.ini`, es decir, en `~/StyXmtr/VoiceKeyer`, en
Windows `C:\Users\<nombre>\StyXmtr\VoiceKeyer`. Si ya grabó con una versión
anterior, StyXmtr copia esas grabaciones allí una vez, en el primer arranque.
La carpeta antigua queda tal como está.

Cada grabación es un archivo WAV: PCM, mono, 16 bits, 16 kHz. En este formato
también puede poner en la carpeta anuncios propios, por ejemplo de un editor de
audio, con el nombre de la memoria, es decir, `m3.wav` para M3. Un archivo en
otro formato StyXmtr lo muestra como memoria vacía y no lo reproduce.

### 7.6 Sección FreeDV: RADE

RADE es la voz digital de FreeDV. Una red neuronal empaqueta su voz en una
señal de datos y la desempaqueta de nuevo en el receptor. Elija **RADE** o
**RADE V2** y hable como en SSB. Ambos lados necesitan la misma versión.

**Nota:** FreeDV publicó RADE V1 y V2 como formas de onda fijas en
diciembre de 2026. StyXmtr trabaja con rade_c 2.0.0, la versión oficial en C.
StyXmtr aún no se ha comprobado frente al FreeDV 3.0 definitivo, porque ese
programa todavía no ha salido.

En recepción, la sección muestra si RADE está enganchado, junto con la
desviación de frecuencia y la relación señal/ruido. RADE necesita bastante
más potencia que un tono para llegar con seguridad.

RADE V2 solo se engancha si la señal está como mucho unos 31 Hz fuera de la
frecuencia prevista. Si está más lejos, hasta unos 90 Hz, la sección muestra
*desintonizado, VFO más alto* o *desintonizado, VFO más bajo*. De fábrica
ayuda aquí **AFC**, el botón debajo de **RADE V2**: la recepción salta una vez
60 Hz hacia la señal y suele engancharse en unos dos segundos. Si no lo consigue
en tres segundos, o cuando termina el turno, vuelve atrás. El VFO y la frecuencia de transmisión no se
mueven, y la desviación mostrada es la real. El corresponsal le sigue oyendo
desplazado en esa cantidad hasta que uno de los dos corrija la sintonía. Sin
AFC, gire el VFO en la dirección indicada hasta que RADE se enganche. A partir de unos 94 Hz de desviación,
V2 puede engancharse a una portadora equivocada y la voz resulta
incomprensible. En QO-100 la corrección por baliza suele mantener la desviación
muy por debajo.

RADE V2 transmite, además de la voz, el indicativo, igual que FreeDV 3.0.
StyXmtr envía el indicativo que figura en *Ajustes > Radio* y, si
está vacío, el registrado. Un indicativo cambiado vale a partir de la próxima
conexión con el Pluto. Hasta ocho caracteres caben en un ciclo de unos 4,5 s;
los más largos, como VE3/KG6AOV/MM, necesitan dos. Un indicativo recibido
aparece en una lista en la sección FreeDV, con la hora (UTC) y la frecuencia
de la otra estación, como en Transcription. La línea más reciente está abajo y
**Clear** vacía la lista. Se crea una línea nueva con otro indicativo o con un
nuevo cambio. Además, el indicativo aparece 30 segundos sobre el espectro, en
la frecuencia de la otra estación, como con QTOC. Un clic sintoniza allí. RADE
V1 no transmite indicativo.

En QO-100, RADE y RADE V2 le llevan a la frecuencia de llamada 10489,640
MHz, con el VFO A y sin split. Si en RADE sale del segmento DIGI del plan de
banda (10489,580 a 10489,650 MHz), el modo vuelve a USB. En *Ajustes → Radio* puede permitir FreeDV en todo el transpondedor NB. Sobre la cascada, la
franja de anuncios muestra la marca **FreeDV**. Un clic en ella sintoniza
10489,640 MHz y activa, de fábrica, RADE V2. Puede ocultar la marca en *Ajustes > Etiquetas frec.* Si ha desmarcado RADE y RADE V2 en *Ajustes > Apariencia*,
desaparecen la sección FreeDV y su botón. La marca entonces solo sintoniza.


### 7.7 Sección Recording

Recording existe en los dos diseños. La sección tiene dos filas: arriba el
audio, abajo I/Q.

**● Record** graba la recepción tal como llega. La grabación empieza
enseguida, un segundo clic la termina. Mientras dura, el botón muestra cuánto
tiempo lleva. El archivo se llama según la fecha y la hora en UTC y la
frecuencia en kHz, por ejemplo `20261125_143012UTC_10489750kHz.wav`.
StyXmtr no sube el nivel, y el volumen solo actúa en el altavoz: al 10 % la
grabación suena igual de fuerte que al 100 %.

Mientras transmite, Record graba también su micrófono, tal como sale: después
de Mic NR, ecualizador, ganancia y Mic Mute. El voice keyer y Play también
quedan en el archivo. Recepción y micrófono van mezclados en una sola pista.
Por QO-100 se oirá por eso dos veces, directamente y un cuarto de segundo
después desde el satélite. En los modos de datos Record graba solo la
recepción, y la grabación I/Q nunca contiene el micrófono.

**▶ Play** transmite enseguida la última grabación. Con **File …** elige en
su lugar otro archivo WAV o MP3, que Play transmite después. Durante la
reproducción el botón muestra cuánto falta. Un segundo clic, el PTT o el VOX
la interrumpen.

La reproducción sigue el mismo camino que el Voice-Keyer. El PTT se activa y
el archivo ocupa el lugar del micrófono. Pasa por el ecualizador, Mic Mute y
los ajustes de Transmisión. Solo +20 dB y la ganancia del micrófono no se
aplican, porque el archivo ya está a nivel completo. En USB-D, LSB-D, CW-D y
CW-R-D Recording no transmite, ni mientras transmite el Voice-Keyer.

Carpeta y formato se fijan en *Ajustes > Audio* (apartado 10). Si no elige
otra cosa, las grabaciones están en la carpeta `StyXmtr/Aufnahmen` de su
carpeta de usuario. StyXmtr guarda el MP3 a 64 kbit/s mono.

**La fila I/Q.** Debajo, StyXmtr puede grabar todo el espectro que muestrea el
Pluto, no solo el audio. Más tarde lo reproduce como si fuera en directo. Así
funciona también Data (IQ) Recording en SDR Console.

**● IQ Record** inicia la grabación, un segundo clic la termina. Al lado ve el
tamaño y el número de partes. El archivo va a la misma carpeta que las
grabaciones de audio y se llama según la fecha, la hora en UTC y el centro del
espectro, por ejemplo `20261125_143012UTC_10489750kHz_IQ.wav`. Tiene dos
canales, I y Q, y por encima de 4 GB pasa a RF64. A 1,344 MS/s, con 16 bits
ocupa unos 19 GB por hora. Con división, los archivos se llaman `_001`, `_002`
y así sucesivamente. Si el disco no da abasto, la fila avisa de bloques
perdidos.

**▶ IQ Play** reproduce la última grabación I/Q, **IQ File …** elige otra. El
archivo ocupa entonces el lugar del Pluto. Cascada, demodulación, filtros y
S-meter funcionan como en directo, y puede sintonizar libremente dentro de la
grabación. IQ Play une solo las grabaciones divididas. El botón muestra el
tiempo restante. Al final, o tras un segundo clic, StyXmtr vuelve al Pluto, a
la frecuencia de antes.

Hay algunos límites. IQ Play necesita el Pluto conectado, porque marca el
ritmo, y la grabación debe tener la misma frecuencia de muestreo. Durante la
reproducción StyXmtr no transmite ni graba nada nuevo. Si el rig funciona en
otro ordenador de la red, como la Pi junto a la antena, no hay fila I/Q. StyXmtr
también reproduce otros archivos WAV con I y Q si la frecuencia central está en
el nombre, por ejemplo `10489.550MHz` o `10489550kHz`.

### 7.8 Sección HamDRM: transmitir y recibir imágenes y archivos

HamDRM es SSTV digital, tal como lo usan EasyPal y QSSTV. La imagen llega o bien
exactamente como se transmitió, o bien con huecos que puede volver a pedir. No
hay ruido en la imagen como en la SSTV analógica. La sección tiene tres
columnas: Transmitir con, Para transmitir e Imagen actual. También
pueden ir así archivos pequeños.

**Nota:** HamDRM es experimental. La transmisión está probada por QO-100. Una imagen, un mensaje y un
archivo llegaron completos a través de un WebSDR. El intercambio con EasyPal y
QSSTV está probado en el ordenador. Faltan la recepción y la petición de
segmentos con una segunda estación por radio.

![La sección HamDRM. A la izquierda los ajustes para transmitir, a la derecha una imagen que está llegando.](images/es/hamdrm.png)

**Recibir.** Ponga USB-D. En el segmento digital de QO-100 lo hace por usted *Mode
Follow Bandplan* (apartado 5.1). USB también sirve, pero desactive allí NR y Auto notch,
ambos perjudican la señal. **REQ Auto** solo transmite en USB-D y LSB-D.
**Receive** inicia la búsqueda. StyXmtr reconoce por sí mismo modo, QAM y ancho.
A la derecha de la imagen, una barra muestra cada segmento que ya ha llegado. El
indicativo, el nombre del archivo y los datos de la señal están en el mismo marco
que la imagen, a su derecha. Si la
otra estación transmite sin RS, la imagen también va creciendo, primero borrosa
y luego nítida. **Large** la muestra grande en una ventana propia.
Cuando ha llegado todo, allí pone «completo» y la barra está toda en verde. Con RS eso ocurre antes de que llegue el último segmento.

**Folder** cambia de la imagen a la lista de imágenes y archivos recibidos. Un clic en
una entrada la muestra; otro en Folder vuelve sin elegir nada. Los archivos están en
la carpeta `HamDRM`, junto a las grabaciones (apartado 7.7). Un doble clic en la
imagen la abre. StyXmtr forma el nombre del archivo con la
hora, la frecuencia y el indicativo. Lo que no es
ni una imagen ni un archivo permitido se descarta.
Mientras transmite, la recepción se detiene. Receive está activado tras
la instalación: esperar apenas cuesta cálculo, y así no se pierde ninguna transmisión. Si lo apaga, sigue apagado tras el
siguiente inicio del programa. También el **Preset** para ordenadores poco potentes lo apaga.

**Transmitir.** **Add …** añade imágenes a la lista; se transmiten las marcadas.
Ambas listas muestran una pequeña vista previa de cada imagen; en los archivos, la
extensión. StyXmtr reduce antes las imágenes y muestra la duración en el botón **Send**. Send las
transmite una tras otra, **Stop** corta al instante. Lo que ya se ha transmitido
pierde su marca, y el siguiente Send no lo repite. Si ajusta un tiempo en
**Repeat**, las marcas se quedan y la ronda vuelve a empezar tras ese tiempo, hasta
que pulse Stop. De fábrica, Repeat está en «Apagado». Si
Receive está activado y está llegando una imagen, espera a que termine.

Mientras transmite, a la derecha en el marco de la lista hay una barra roja. Al principio está
llena y se vacía hasta que todo ha salido. Al lado se lee cuánto hay que transmitir,
cuánto ha salido ya, cuánto dura la transmisión y cuánto falta.

Para transmitir, StyXmtr necesita su indicativo de los ajustes. Se transmite en
USB-D o LSB-D. En cualquier otro modo **Send** está bloqueado, y
StyXmtr indica debajo el motivo. El micrófono y el roger beep quedan apagados. Si una imagen dura más de
lo que permite el temporizador PTT (5 minutos de fábrica), StyXmtr no deja
transmitirla. La frecuencia la elige usted; StyXmtr no limita HamDRM a
una parte del plan de banda.

| Selección | Efecto |
|---|---|
| Mode | A es el más rápido, B soporta mejor el multitrayecto, E el que más |
| QAM | 4 es el que llega con más seguridad y basta con casi 6 dB de S/N. 16 y 64 son más rápidos, pero necesitan más: 16 desde 11 dB, 64 desde 16 dB, siempre en modo A |
| Width | ancho de la señal, 2,3 o 2,5 kHz |
| RS | protección contra errores en toda la imagen. RS1 repone hasta un 12 % de segmentos perdidos, RS2 un 25 %, RS3 un 37 %, RS4 un 50 %. A cambio, la transmisión dura más |
| Size | lado mayor de la imagen, de 320 a 1280 píxeles. Las imágenes más pequeñas se quedan como están. Con 1280 píxeles una imagen tarda mucho: algo más de siete minutos con 4-QAM, más de lo que permite de fábrica el temporizador PTT, y algo más de tres minutos con 16-QAM, en modo A con RS1 y *Normal* |
| Quality | *High* se ve mejor y tarda más |

De fábrica están A, 4-QAM y RS1. Así, una imagen típica de 320 píxeles tarda algo
menos de un minuto.

StyXmtr transmite las imágenes pequeñas siempre sin RS, aunque esté elegido. Con
RS, EasyPal a menudo no muestra transmisiones tan cortas. Con RS1 y el modo A, el
límite está en unos 3 kB con 4-QAM, 8 kB con 16-QAM y 12 kB con 64-QAM. Si falta
algo, ayuda **Resend**.

Vigile el nivel. La señal tiene picos altos y no tolera la saturación. Si la
sección avisa de que actúa el ALC o el limitador, baje la potencia. En QO-100
vale lo de siempre: no más fuerte que la baliza.

En QO-100 transmita en USB-D. En LSB-D su señal queda por debajo de la frecuencia
ajustada, y quien escuche allí en USB no recibe nada. Para el modo A con 4-QAM la
otra estación necesita casi 6 dB de S/N; por radio llegó una imagen completa con
7 dB. En QO-100 lo mejor es 4-QAM: para 64-QAM su señal tendría que ser más de 10 dB
más fuerte y quedaría casi siempre por encima de la baliza.

**Leer la transmisión propia.** QO-100 es un satélite dúplex, así que puede
observarse a sí mismo. Marque **Leer la transmisión propia** y active Receive. Al
transmitir, «Imagen actual» muestra lo que vuelve del satélite, con segmentos y S/N.
Con ello ajusta la potencia: si el S/N es justo, suba un poco, pero quédese por debajo
de la baliza. No se guarda nada. Si antes había una imagen con huecos, vuelve a estar
allí tras la transmisión. En otras bandas la marca no tiene efecto. El S/N es el de su
propia estación; en la otra puede ser distinto.

**Recomendación.** Tras una transmisión leída, StyXmtr sabe con qué fuerza vuelve su
señal de QO-100 y propone, bajo «Transmitir con», el modo más rápido que aún llega con
seguridad. **Apply** ajusta así Mode, QAM y RS. Nada cambia por sí solo.

| S/N | Recomendación |
|---|---|
| menos de 8 dB | A, 4-QAM, RS2, la señal es débil |
| de 8 a 14 dB | A, 4-QAM, RS1 |
| de 14 a 19 dB | A, 16-QAM, RS1 |
| desde 19 dB | A, 64-QAM, RS1 |

Incluye 3 dB de reserva. Si cambia la potencia o la banda, la medida deja de valer y
StyXmtr pide otra. Si la otra estación recibe peor que usted, elija mejor un escalón
menos.

**Archivos.** Además de imágenes, **Add …** admite `.txt`, `.adi`, `.csv`, `.gpx` y
`.pdf`. Salen sin cambios; Size y Quality solo valen para las imágenes. Vigile la
duración: ya 20 kB tardan con A y 4-QAM alrededor de un minuto y medio.

Los archivos recibidos figuran en la lista con su extensión y están en la carpeta
`HamDRM/Files`. StyXmtr solo los guarda y nunca los abre. Un archivo viene de una
estación ajena, así que mírelo bien antes de abrirlo. EasyPal y QSSTV
aceptan los cinco tipos. EasyPal muestra él mismo los textos y puede
abrir otros archivos enseguida con el programa asignado.

**Mensajes.** A la derecha de la imagen actual se escriben textos cortos, por ejemplo
«599, gracias por la imagen, 73», de hasta 200 caracteres. Si la ventana es demasiado
estrecha, los mensajes quedan debajo de las tres columnas. **Send**, junto al campo,
transmite el texto una vez. Incluso una frase tarda algo
más de 20 segundos, porque el preámbulo y la cabecera duran siempre lo mismo. Los
mensajes propios figuran en la lista con su indicativo y en letra atenuada. El más
reciente está arriba y a los anteriores se llega con la barra
de desplazamiento. **Stop**, en Para transmitir, interrumpe; el texto
se queda entonces en el campo.

**Transmitir con Intro.** Si pulsa Intro en el campo de texto, StyXmtr solo
transmite el mensaje en una frecuencia libre. Libre significa: durante 3 segundos no
ha llegado ninguna señal de este modo y el S/N en el filtro está por debajo de 3 dB.
Si la frecuencia está ocupada, el texto queda en el campo y debajo aparece un aviso.
Así StyXmtr no detecta una señal muy débil, por eso escuche también usted. **Send**
transmite siempre de inmediato.

EasyPal muestra sus mensajes, y lo que allí sale con *Send Text* aparece en StyXmtr.
Las letras con acento llegan bien. Los alfabetos que EasyPal no conoce, como el
cirílico, solo los lee StyXmtr. Los mensajes recibidos se guardan también como `.txt`
en `HamDRM/Files`. La lista queda vacía al cerrar el programa.

**Segmentos que faltan.** Si su imagen tiene huecos, **REQ Missing** los
pide a la estación emisora. Para ello StyXmtr sale brevemente al aire. Hasta que llega el reenvío, la imagen y la
barra siguen mostrando los huecos. A la inversa, **Resend** aparece cuando otra
estación necesita segmentos de una de sus imágenes, con el indicativo, la
cantidad y la duración debajo. Si preguntan varias estaciones, StyXmtr reúne
las peticiones y un solo reenvío sirve a todas. Sin la casilla
**REQ Ack Auto**, StyXmtr nunca reenvía nada por sí mismo.

**Varias imágenes con huecos.** Si una estación envía varias imágenes seguidas, espere
al final de la serie y haga clic una vez en **REQ Missing**. StyXmtr pide una tras otra
todas las imágenes con huecos, cada una una vez, empezando por la última que se oyó.
También funciona si la última imagen está completa. Junto al botón se ve cuántas
quedan pendientes. Antes de cada nueva petición StyXmtr espera el reenvío y muestra la
cuenta atrás; **Stop** la cancela. Si no llega respuesta, sigue con la imagen siguiente
al cabo de unos 20 segundos. Si cambia de frecuencia o de modo, o cierra la sección,
StyXmtr deja de pedir. Con **REQ Auto** todo esto ocurre sin clic. StyXmtr recuerda las
últimas ocho transferencias mientras Receive siga activado, y solo pide imágenes de la
última hora en la misma frecuencia.

**REQ Auto.** Con esta casilla StyXmtr pide los segmentos que faltan
sin que haga clic. Tras el final de la transmisión espera de 5 a 8 segundos y
muestra la cuenta atrás; **Stop** la cancela. La espera varía un poco cada vez, para
que no transmitan varias estaciones a la vez. Por imagen salen como mucho dos
peticiones, la segunda al cabo de unos 20 segundos como pronto si no ha llegado nada
nuevo. Si entretanto ha cambiado de frecuencia, StyXmtr no transmite. Aun así, escuche la
frecuencia: StyXmtr solo reconoce allí HamDRM, no un contacto en SSB. Active la
casilla solo mientras esté en la estación. Tras cada inicio está desactivada.

**REQ Ack Auto.** Con esta casilla StyXmtr envía los segmentos pedidos
sin que haga clic en **Resend**. Espera hasta que nadie transmita HamDRM durante 10
segundos, para que todas las estaciones puedan pedir y un solo reenvío sirva a todas.
La cuenta atrás aparece debajo de **Send**; **Stop** la cancela. Por imagen, StyXmtr
reenvía como mucho tres veces; después decide usted con **Resend**. Solo funciona con
Receive activado y en la frecuencia en la que salió la imagen. También aquí: escuche
la frecuencia y active la casilla solo mientras esté en la estación. Se desactiva al
cerrar la sección HamDRM y está desactivada tras cada inicio.

**Autoprueba.** Con ella prueba REQ y Resend por QO-100 usted solo. Marque una
imagen en la lista, active **Receive**, **Autoprueba**, **REQ Auto** y **REQ Ack
Auto** y pulse **Send**. StyXmtr trata entonces su transmisión como la de otra
estación y al recibirla descarta un trozo a propósito. La imagen sale completa.
Después pide el trozo que falta, oye su propia petición por el satélite y reenvía el
trozo. Sin las dos casillas, haga clic usted mismo en **REQ Missing** y **Resend**.
Con archivos funciona igual.

StyXmtr transmite para ello hasta tres veces, así que escuche antes la frecuencia.
No se guarda nada, tampoco en la lista de imágenes recibidas. Si StyXmtr oye otra
estación, la prueba termina. Solo funciona en QO-100, y la casilla se desactiva al
cerrar la sección y tras cada inicio del programa. La prueba no muestra qué ocurre
cuando varias estaciones piden a la vez. La prueba necesita dúplex: si la radio está
en *Simplex* (apartado 3.1), la casilla está bloqueada.

**Mensajes en la autoprueba.** Si envía un mensaje con la autoprueba activada,
aparece dos veces en la lista con su indicativo: en letra atenuada, tal como salió,
y en letra normal, tal como volvió por el satélite. Aquí StyXmtr no introduce ningún hueco.

Se pueden reenviar segmentos de las últimas ocho imágenes desde el inicio del
programa. Deje Receive activado hasta que la imagen esté completa: al
desactivarlo se pierden los segmentos ya recibidos.

### 7.9 Sección ALT-Modem: más rápido o con menos señal

ALT significa **Adaptive LDPC Transfer**. Es un modo propio de StyXmtr para imágenes,
archivos pequeños y mensajes. LDPC es una protección contra errores que también usa la
televisión por satélite: el emisor añade tanta información adicional que el receptor
calcula por sí mismo las partes dañadas. «Adaptive» quiere decir que usted elige entre
seis niveles, de lento y seguro a rápido. La ventaja: con la misma señal, una imagen sale
más o menos el doble de rápido que con HamDRM. O bien llega todavía donde HamDRM ya no alcanza.

**Nota:** El ALT-Modem es experimental, y la otra estación también necesita StyXmtr.
EasyPal y QSSTV no lo entienden. Tres de los seis niveles están probados por QO-100.
Con la misma potencia, QPSK aún llegó completo cuando HamDRM ya tenía huecos. La
petición de partes que faltan y los mensajes funcionaron allí en la autoprueba; con
una segunda estación aún no se ha probado ninguna de las dos cosas.

El procedimiento es abierto. El capítulo 17 describe con exactitud cómo está
construida la señal, para que también otros programas puedan emitirla y leerla.

![La sección ALT-Modem. Está dispuesta como HamDRM, con solo cuatro opciones a la izquierda.](images/es/alt_modem.png)

La sección está dispuesta como HamDRM (apartado 7.8) y se maneja igual: **Receive**, la
lista para transmitir, **Folder**, **Large**, **Repeat**, la lectura de la transmisión propia,
**Autoprueba**, **REQ Missing**, **REQ Auto**, **Resend**, **REQ Ack Auto** y los mensajes. También aquí:
USB o USB-D, NR y Auto notch desactivados, y nunca más fuerte que la baliza.

**Leer la transmisión propia** muestra, mientras transmite por QO-100, lo que vuelve
del satélite: imagen, segmentos y S/N. Así ve si su potencia basta, y después StyXmtr
puede recomendarle un nivel adecuado.

**Autoprueba** sirve para practicar cuando no hay otra estación a mano. Su propia
transmisión cuenta entonces como la de otra estación, y de las imágenes y los
archivos se pierde a propósito un trozo al recibirlos. El trozo es tan grande que ni
siquiera los bloques de reserva lo sustituyen. Así prueba REQ y Resend usted solo.
Para los contactos normales, deje la casilla desactivada. Los pasos están en el
apartado 7.8.

Respecto a HamDRM solo cambia lo siguiente:

* **Mode** sustituye a Mode, QAM y Width y solo vale para su propia transmisión. En
  recepción no hay que ajustar nada: StyXmtr reconoce el nivel por sí solo. Para ello,
  cada bloque lleva su propio identificador. Así, la otra estación puede cambiar de nivel
  en cualquier momento, y usted también puede incorporarse en mitad de una transmisión.
  Los bloques anteriores los pide después.
* **Reserve** añade bloques adicionales al final de la transmisión. Un bloque es un trozo
  de la imagen y dura de 2 a 9 segundos según el nivel. Cada bloque de reserva sustituye a
  cualquier bloque perdido por el camino, por ejemplo por una interferencia breve. Así, una
  imagen llega a menudo completa sin que nadie tenga que pedir nada. De fábrica es el 10 %,
  es decir, un bloque en una imagen de 12; con el 20 % son dos. *off* desactiva la reserva.
  Los mensajes, los reenvíos y, con el 10 %, las imágenes de menos de cinco bloques salen
  sin reserva.
* La otra estación puede estar hasta a 320 Hz de su frecuencia; con HamDRM, solo a 140 Hz.
  Naturalmente, su filtro de recepción tiene que dejar pasar la señal. FIL 0 en USB-D lo hace.
* La recepción cuenta en kB en vez de segmentos. La barra divide el archivo en partes iguales.
* Al transmitir, una barra roja a la derecha de la lista muestra cuánto falta. Al
  principio está llena y al final vacía. Al lado se lee la cantidad de datos, lo ya
  transmitido, la duración y el tiempo restante, como en la imagen de abajo.
* Los mensajes salen rápido: con QPSK 1/2 una frase corta tarda algo más de 2 segundos y
  un texto de 200 caracteres algo más de 4 segundos. Con HamDRM son unos 20 segundos.
* Las partes que faltan salen automáticamente un nivel más seguro que la imagen. El
  nivel rápido era, al parecer, demasiado rápido.
* Una imagen se forma en dos pasos: pronto ve el motivo completo, todavía borroso.
  Después se vuelve nítida de arriba abajo, franja por franja, en ocho franjas con
  640 × 480 píxeles. Si falta una parte, solo queda borrosa la franja a la que
  pertenece.
* Para ello usa un formato de imagen propio. Con 640 píxeles necesita, de media, más o
  menos la mitad de datos que JPEG 2000 con HamDRM. Una versión anterior de StyXmtr no
  puede leer estas imágenes, así que ponga ambas estaciones en la misma versión.
* **REQ Auto** espera solo de 4 a 7 segundos y **REQ Ack Auto** 9 segundos, porque el
  ALT-Modem detecta otra transmisión antes que HamDRM.
* Lo recibido está en la carpeta `ALT-Modem`. StyXmtr guarda las imágenes de su propio
  formato como PNG, y las muy grandes como JPEG, para que cualquier programa las abra.

![Una transmisión en curso. A la derecha de la lista se vacía la barra roja, y al lado se leen cantidades y tiempos.](images/es/alt_modem_tx.png)

| Mode | Recomendado con una S/N | Duración de una imagen de 640 × 480 píxeles, *Normal* |
|---|---|---|
| BPSK 1/2 | por debajo de 2,3 dB | 1:40 min |
| QPSK 1/2 | desde 2,3 dB | 0:50 min |
| QPSK 3/4 | desde 5,4 dB | 0:35 min |
| 8PSK 2/3 | desde 8 dB | 0:25 min |
| 16APSK 2/3 | desde 10,3 dB | 0:20 min |
| 16APSK 3/4 | desde 12 dB | 0:20 min |

Las duraciones son sin reserva; el 10 % de fábrica suele añadir un bloque a una imagen así. Son valores medios. Según el motivo, tarda la mitad o casi el doble.
Los valores de S/N incluyen 2 dB de reserva. Por debajo de −0,8 dB ni siquiera BPSK 1/2 es
seguro, y solo ayuda más potencia. De fábrica están QPSK 1/2, 10 % de reserva, 640 píxeles y *Normal*. Si lee su propia
transmisión por QO-100, StyXmtr propone después el nivel adecuado, y **Apply** lo ajusta.

**Qué significa el offset en Hz.** Durante la recepción, junto a Mode y S/N aparece un
valor como *+25 Hz*. El ALT-Modem transmite siempre en torno a 1550 Hz en el audio. Si una
señal llega a 1575 Hz, StyXmtr muestra +25 Hz. En USB, el signo más significa que la otra
estación está más alta que su frecuencia de recepción. StyXmtr lo mide con los símbolos
conocidos que contiene cada bloque. Por eso el valor se renueva con cada bloque leído sin
errores y después se queda como está.

Incluye todo lo que separa a las dos estaciones: la frecuencia de transmisión de la otra
estación, su propia frecuencia de recepción con el RIT y el resto de la deriva del LNB que
deja la corrección por baliza. El offset no le dice cuál de las dos está desviada. No
tiene que reajustar nada: hasta ±320 Hz, el receptor lo corrige por sí mismo.

Si lee su propia transmisión por QO-100, la otra estación queda fuera de la cuenta. Con RIT
y XIT desactivados y la baliza enganchada, ve básicamente su propio error de transmisión.
Con **QTOC** (apartado 7.1) puede medirlo y calibrarlo con precisión.

## 8. QO-100: baliza y baliza multimedia

### 8.1 Sección Sinc. baliza

El LNB de su parábola se desplaza con la temperatura, a veces varios kHz. Sin
remedio, todas las estaciones irían derivando lentamente por la cascada. Por
eso StyXmtr busca tras abrir las balizas del transpondedor y sigue la baliza
central. Mide cuánto se aparta de su valor nominal de 10489,750 MHz y elimina
esa desviación en recepción, como un navegador que contrasta continuamente su
posición con un faro.

Además de la deriva del oscilador local (LO) del LNB, hay otras desviaciones de
frecuencia que surgen en el trayecto de transmisión. StyXmtr las compensa del
mismo modo:

* **Envejecimiento del OCXO en el transpondedor del satélite:** desplaza la
  frecuencia unos -170 Hz (a fecha de 12/2026) respecto al valor nominal de
  8089,50 MHz.
* **Desplazamiento Doppler:** el satélite se mueve lentamente en torno a su
  posición nominal. Eso supone unos ±30 Hz, con un periodo de un día sidéreo.

*Fuente: Hans J. Hartfuss - DL2MDQ*

A la izquierda ve la **Baliza central** en espectro y cascada. Si la búsqueda se
equivoca, haga clic en la baliza. Queda entonces *fijada*, y **Auto** la libera
de nuevo. StyXmtr lo recuerda para cada radio por separado. **Decodificar** abre
el texto de baliza (apartado 8.2). En el centro, **Desviación** muestra la
desviación medida durante los últimos 5, 15 o 60 minutos.

A la derecha está el **Estado**: *buscando*, *enganchada* o *perdida,
mantenida*. Debajo siguen la desviación, la deriva en Hz por minuto, el margen
de portadora, la calidad y el número de mediciones. Si en *Seguimiento fino*
pone «enganchada», un lazo de control mantiene además la frecuencia con más
precisión, como un control de crucero que compensa solo las pequeñas
pendientes.

La búsqueda solo abarca ±600 kHz. Si su LNB tiene un oscilador distinto de
9750 MHz, introdúzcalo en *Ajustes > Radio*.

### 8.2 Texto de baliza

La baliza central envía líneas de texto en PSK. La ventana las muestra bloque
a bloque con la hora, leídas sin codificar o con corrección de errores. Sin la
baliza enganchada no hay texto.

### 8.3 Sección Baliza MM

La baliza multimedia de AMSAT-DL transmite justo por debajo de la baliza CW
superior. Lleva el DX-cluster, los espectros de ambos transpondedores y
boletines de AMSAT. StyXmtr la lee siempre mientras el Pluto está en QO-100,
esté donde esté el VFO.

La sección muestra la recepción (*recibiendo*, *demasiado débil*,
*buscando*), la calidad de recepción a lo largo del tiempo y los archivos que
van llegando. La calidad se llama MER. Imagine una diana: cuanto más juntos
estén los puntos recibidos alrededor del centro, más alto es el valor. Por
debajo de unos 11 dB solo pasa una parte de las tramas. Un archivo está
completo solo cuando han llegado todas sus partes. Las que faltan llegan en la
siguiente pasada.

**DX spots** abre una ventana con los anuncios de la baliza, el más
reciente arriba. Los anuncios aparecen también encima de la cascada.
**History** muestra todos los archivos guardados, también los de sesiones
anteriores, y *Show* abre uno solo. StyXmtr guarda los archivos terminados
en la carpeta `mmbeacon` de la carpeta de datos.


## 9. Trabajar con otros programas

### 9.1 WSJT-X y FreeDV

Para que WSJT-X o FreeDV puedan controlar StyXmtr, StyXmtr habla el protocolo
de `rigctld` de Hamlib. Es una especie de idioma común que entienden casi
todos los programas de radio. Active la salida en *Ajustes > Interfaces*, o
arranque con `--rigctld`. En WSJT-X ajuste entonces:

* Rig: *Hamlib NET rigctl*, dirección `127.0.0.1:4532`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*

El audio se lleva por un cable virtual (por ejemplo, VB-Cable). Es una
tarjeta de sonido que solo existe dentro del ordenador: lo que un programa
reproduce en ella, el otro lo oye. *Ajustes > Audio* tiene para ello una vía
de datos propia: *Salida al programa de datos* y *Entrada del programa de
datos*. En cuanto elige USB-D o LSB-D, StyXmtr usa esos cables en lugar del
altavoz y el micrófono, y vuelve a cambiar cuando usted cambia de modo. Elija
los mismos cables en WSJT-X.

Si no necesita ningún cable, por ejemplo porque WSJT-X recibe el audio por TCI o
porque usa HamDRM, elija **sin cable**. StyXmtr no abre entonces ninguna tarjeta
de sonido. Recording, HamDRM, el ALT-Modem y TCI siguen recibiendo el audio. Con
la entrada en *sin cable*, la tecla PTT queda bloqueada, porque no llegaría
audio. Por TCI, HamDRM y el ALT-Modem puede seguir transmitiendo. Los datos CW
ofrecen la misma opción (apartado 9.6).

El audio pasa sin cambios: sin +20 dB, ecualizador, ganancia, Mic Mute,
AF, AF Mute, VOX, compresor ni paso alto. Tampoco actúan aquí los demás
reguladores de Juego AF 1 y Juego AF 2. En su lugar vale un nivel fijo: debajo
de la salida y debajo de la entrada hay un campo **Nivel** en dB, de −30 a
+12 dB, 0 dB de fábrica. El nivel para WSJT-X se ajusta, por tanto, ahí y no
con el volumen.

Para que se vea enseguida, en los modos de datos estos botones y reguladores
aparecen atenuados y bloqueados, igual que el Voice-Keyer. Sus ajustes se
conservan y vuelven a valer en cuanto elige, por ejemplo, USB. PWR, ALC y el
temporizador de PTT siguen actuando. El apartado 9.8 muestra todo el camino de la
señal en recepción y transmisión.

En QO-100 el audio de recepción llega en USB-D y LSB-D 0,15 s más tarde que en
USB y LSB. StyXmtr espera ese tiempo hasta tener la corrección de baliza para
ese preciso momento. Así desaparece casi todo el temblor del LNB, y HamDRM se
recibe con menos S/N. En WSJT-X el valor *DT* sube unos 0,15 s, lo que no
afecta a la decodificación.

Al cambiar a USB-D o LSB-D, StyXmtr desactiva RIT, XIT y el silenciador (SQL).
Después puede volver a activar RIT y XIT si los necesita.

Si la vía de datos se queda en «igual que el altavoz» e «igual que el
micrófono», los datos también van por el altavoz y el micrófono.

WSJT-X conmuta por la misma vía que el PTT. Con `--no-tx` tampoco puede
transmitir.

**Sin cable virtual: TCI.** WSJT-X a partir de la versión 3 y algunos otros
programas también hablan TCI. El control, el audio de recepción y el de
transmisión van por una sola conexión, así que no necesita un cable virtual.
Active el **Servidor TCI** en *Ajustes > Interfaces* o arranque con `--tci`. En
WSJT-X ajuste:

* Rig: *TCI Client RX1*, dirección `127.0.0.1:50001`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*
* active *Use TCI Audio* y reinicie después WSJT-X

El puerto se puede cambiar junto al interruptor si ya lo usa otro programa. El
volumen, AF Mute y los niveles de *Audio* no influyen en el audio por TCI.
Mientras un programa transmite por TCI, el micrófono y la entrada de datos
callan. La potencia se ajusta como siempre con PWR o con el control *Pwr* de
WSJT-X.

El audio por TCI tiene dos niveles propios debajo del puerto: **Nivel RX** para
el audio hacia el programa y **Nivel TX** para el audio que viene del programa.
Ambos van de −30 a +12 dB y de fábrica están en 0 dB. Actúan al instante y en
todos los modos. Con el nivel RX se ajusta el indicador de nivel de WSJT-X. Un
nivel TX más bajo reduce también la potencia. StyXmtr limita todo lo que supera
el máximo. Una señal limitada sale distorsionada, se ensancha y molesta a los
vecinos. Por eso, suba el nivel TX por encima de 0 dB solo si el programa
entrega poco nivel. El aviso junto a los campos aparece entonces en el color de
advertencia.

StyXmtr vuelve a recepción cuando el programa pierde la conexión, cuando no
entrega audio durante tres segundos o cuando usted pulsa el botón PTT. Al
servidor solo se llega desde el mismo ordenador. No transporta spots ni CW. Para
que llegue audio, StyXmtr tiene que poder abrir un altavoz o una salida.

**Mandos e indicaciones por TCI.** Un programa también puede ajustar por TCI la
anchura del filtro, el volumen, AF Mute, NR, Auto Notch, el squelch y el HW AGC, y
activar TX-Tune. A cambio recibe el S-meter, la potencia y la frecuencia de
transmisión. Algunos valores son distintos de lo que quizá espere:

* 0 dB de volumen en el programa son el 100 % en el mando *AF*. Más alto solo se
  puede en el propio StyXmtr.
* En el filtro de SSB el programa solo mueve el borde exterior; el interior se
  queda como en el filtro elegido.
* `AGC_GAIN` es en StyXmtr la **Ganancia RF** de 0 a 70 dB. Solo actúa con *HW AGC
  Off*. Con el HW AGC en marcha, el Pluto regula la ganancia por sí mismo y StyXmtr
  no indica ningún valor al programa.
* El S-meter llega en dBm, S9 son −93 dBm. En QO-100 la baliza cuenta como S9, así
  que allí el valor es una comparación con la baliza.
* La potencia es la de la salida del Pluto, antes de su amplificador, y muestra el
  pico. StyXmtr no mide la ROE y por eso indica 0.
* En QO-100 StyXmtr indica la frecuencia de transmisión como en el VFO, es decir,
  en el downlink.

Cuando un programa activa TX-Tune, StyXmtr transmite la señal de Tune elegida. Si
se corta la conexión, TX-Tune se apaga enseguida.

**Split por TCI.** Un programa ve los dos VFO, puede sintonizar ambos y activar o
desactivar el split. Para el programa, el canal 0 es siempre el VFO que usted oye
y el canal 1 el otro, también cuando recibe en el VFO B. Así, en WSJT-X funciona
también *Split: Rig*; *None* sigue funcionando como antes.

Mientras se transmite en split, la frecuencia de transmisión no se mueve, aunque
un programa quiera cambiarla. Si un programa ha activado el split y se
desconecta, StyXmtr lo vuelve a desactivar. El split que activó usted mismo sigue
activado. Eso sí, algunos programas lo desactivan al conectarse, por ejemplo
WSJT-X. Con esto no oirá los dos VFO a la vez. Si el servicio del puente es más
antiguo, los programas no pueden activar el split.

**Datos I/Q por TCI.** Los skimmers y los programas de panorama no necesitan el
audio, sino una sección entera de la banda. La obtienen como flujo I/Q por el
mismo puerto, y en StyXmtr no hay que activar nada más. La anchura de la sección
se ajusta en el programa: 48, 96, 192 o 384 kHz. El transpondedor de banda
estrecha tiene 500 kHz de ancho, así que incluso con 384 kHz solo ve una parte.

Al empezar, la sección queda centrada en la frecuencia de recepción. Si después
gira el VFO, la sección no se mueve. Solo le sigue cuando usted se aleja del
centro más del 40 % de la anchura ajustada, es decir, unos 77 kHz con 192 kHz.
Si hay varios programas en marcha, cuenta el de la sección más estrecha. La
corrección con la baliza vale también para los datos I/Q. El volumen, los
filtros, la reducción de ruido y los niveles de TCI no influyen en ellos.

Si StyXmtr trabaja por la red, los datos I/Q vienen del servicio. Con 384 kHz son
algo más de 12 Mbit/s adicionales; por WLAN es mejor elegir una anchura menor.
Para ello, el servicio debe ser tan nuevo como el programa; uno más antiguo no
entrega I/Q.

### 9.2 LogRunner en el mismo Pluto

En *Ajustes > Interfaces* active **Compartir equipo con LogRunner**. StyXmtr
abre entonces su puerto 52100. En el control del TRX de LogRunner elija el
Pluto, «PlutoTRX se ejecuta» en la red, la dirección `127.0.0.1:52100` y la clave
que StyXmtr muestra al lado.

Ambos ven entonces la misma cascada y oyen la misma recepción. El PTT
pertenece a quien conmutó por última vez. Quien suelta o cierra la conexión
no le quita nada al otro. Si LogRunner se va, StyXmtr sigue funcionando.


### 9.3 Superficies de control y programas propios

La misma salida rigctld llega a casi todo lo que StyXmtr ofrece como
deslizador, selección o botón. Está pensada para superficies de control como
la Logitech MX Creative Console o un Loupedeck, y también para sus propios
scripts.

Donde Hamlib tiene un nombre, StyXmtr usa ese nombre con las unidades de
Hamlib. `L AF 0.5` pone el volumen en el centro del deslizador, es decir,
100 %. `U ANF 1` activa el auto-notch. Así también se benefician otros
programas que hablan Hamlib. Lo que Hamlib no conoce tiene un nombre propio y
usa las unidades de la ventana: `L FILTER_WIDTH 1800` fija el ancho de filtro
en 1800 Hz, `L SCOPE_SPAN s25` el tramo en ±25 kHz y `L SCOPE_ZOOM 4x` el zoom en modo
FIX al cuádruple.

Los comandos principales:

* `L`/`l` para niveles y selecciones, `U`/`u` para interruptores. `l ?` y
  `U ?` listan los nombres.
* `J`/`j` y `Z`/`z` para el desplazamiento RIT y XIT, `N`/`n` para el paso de
  sintonía.
* `V VFOA` o `V VFOB`, `S 1` para split, `G` para A = B, A ⇄ B, cambio de banda
  y un paso arriba o abajo.
* `E 3` y luego `G TO_VFO` recupera la tecla de memoria 3, `G MEM_STORE`
  guarda allí frecuencia y modo. `\get_memories` indica qué teclas están
  ocupadas.
* `\send_voice_mem 2` reproduce M2 del voice keyer, `\stop_voice_mem` lo
  detiene, `\rec_voice_mem 2` graba.
* `\set_ptt_lease 1000` activa un hombre muerto para esta conexión: quien
  ha transmitido debe avisar con `\ptt_alive`, o StyXmtr suelta tras un
  segundo. Así una tecla PTT de la superficie de control no se queda pegada.
* `\dump_controls` devuelve la lista completa con los rangos de valores. Una
  superficie de control puede montar sus teclas a partir de ella.

Todos los nombres, unidades y rangos están en `docs/RIGCTLD.md`.

La transmisión sigue sujeta al mismo bloqueo que el PTT. Con `--no-tx`
StyXmtr rechaza también la potencia, el TX tune y la reproducción del voice
keyer. A diferencia del PTT, el TX tune y el voice keyer siguen funcionando
cuando termina la conexión. Así un script puede lanzar una memoria y
desconectarse enseguida. El TX tune se detiene como muy tarde a los 90
segundos, el voice keyer al final de la grabación. Con *Repetir* sigue hasta
que usted lo detenga.


### 9.4 Controladores MIDI

Un controlador MIDI con codificadores, teclas y faders maneja StyXmtr tan
bien como el ratón, y no tiene por qué ser caro. StyXmtr acepta cualquier
controlador. Usted le muestra una vez qué control debe hacer qué, y lo
recuerda. Para dos aparatos muy extendidos hay una asignación lista.

En *Ajustes > MIDI* elija primero la **Entrada**. Si el aparato está
conectado, StyXmtr lo abre en el acto. Si lo conecta más tarde, StyXmtr lo
nota en medio segundo como mucho. Al lado, **Último** muestra el último
mensaje del aparato, por ejemplo «CC 1, canal 1, valor 65». Así ve enseguida
si el controlador envía algo, y qué.

![Ajustes, página MIDI.](images/es/settings_midi.png)

**Aprender.** En *Nueva asignación* elija una función, pulse *Aprender* y
mueva después el control o pulse la tecla. Gire un codificador unas cuantas
posiciones a la derecha. Así StyXmtr averigua cómo cuenta. Mientras aprende,
no llega nada al Pluto, tampoco desde una tecla de PTT. Si el control ya
estaba asignado, pasa a la nueva función.

Abajo están todas las asignaciones con su **tipo**: *Tecla*, *Control
(absoluto)* o codificador. Los fabricantes cuentan una posición del
codificador de tres maneras. La lista las nombra por los valores de una
posición a la derecha y a la izquierda: *Codificador 1/127*, *Codificador
65/63* y *Codificador 1/65*. El primero y el tercero se ven iguales al girar
a la derecha. Si un codificador va mal al girar a la izquierda, cambie el
tipo aquí. *Quitar* borra una asignación. Todo vale al instante y se
conserva tras reiniciar.

**Qué hacen las funciones.** La mayoría corresponde a un deslizador, una
selección o un botón de la ventana. Un codificador cambia un nivel paso a
paso, un fader en todo el rango, y una tecla sobre una selección avanza una
opción. Algunas se comportan como en el dialpad de la consola Logitech:

* **VFO-DYN** sintoniza 1 Hz por posición si gira despacio, y 10 Hz, 100 Hz o
  1 kHz si gira más rápido. Si gira hacia atrás o se detiene un momento,
  vuelve enseguida a 1 Hz. El subrayado de la frecuencia queda en 1 Hz.
* **VFO (paso propio)** sintoniza un paso por posición. El paso se elige con
  *VFO STEP UP* y *VFO STEP DOWN* o con las teclas *Paso 1 Hz* a
  *Paso 100 MHz*.
* Un **control absoluto en el VFO** también sirve, para aparatos sin
  codificadores. Cada cambio cuenta entonces como una posición. Eso sí, topa
  en sus extremos.
* Mantenidas, **repiten**: *Paso arriba* y *Paso abajo* cada 0,1 s, el
  volumen en pasos de 5 % cada 0,15 s, *Memoria arriba* y *abajo* y
  *VFO STEP* cada 0,4 s, *Banda arriba* y *abajo* cada 0,5 s.
* **Juego AF 1** y **Juego AF 2** cambian altavoz y micrófono (apartado 4.1). La
  tecla del juego activo se ilumina si el aparato tiene LED.
* **Memoria 1 a 10**: una pulsación corta recupera la memoria. Si la mantiene
  medio segundo, StyXmtr guarda allí frecuencia, modo, filtro, NR y SQL.
* **Voice keyer M1 a M8**: una pulsación corta reproduce la memoria. Si la
  mantiene medio segundo, empieza la grabación. La siguiente pulsación en la
  misma tecla la termina.
* **MR1 a MR8 sí/no**: una pulsación corta conmuta el receptor Memory. Si la
  mantiene medio segundo, guarda el VFO, como en la ventana. **MR1 a MR8 audio sí/no** deja
  su audio en el altavoz; la siguiente pulsación lo suelta. Solo funciona mientras
  el receptor está encendido. *MR1 > VFO* funciona como el
  botón MR > VFO de la ventana (sección 6.4).
* **Roger beep**, **CW ID** y **QTOC-Decode** se encienden y se apagan. *Enviar
  QTOC* inicia la medición o la cancela, *QTOC Apply* adopta el valor.
* **PTT (mantener)** transmite solo mientras la tecla está pulsada, como mucho lo que permite el temporizador PTT seguido (de fábrica 5 minutos,
  sección 10). Si alguien tira del cable, StyXmtr suelta el PTT en el acto.
  Con `--no-tx` StyXmtr tampoco transmite por MIDI.
* **PTT (enclavado)** transmite con la primera pulsación y vuelve a recepción
  con la segunda, como el botón PTT de StyXmtr. Si StyXmtr ya está
  transmitiendo, por ejemplo desde ese botón, una pulsación vuelve a
  recepción. También aquí rige el temporizador PTT. Si está en 0, StyXmtr transmite sin límite de tiempo. Si alguien tira del cable, StyXmtr pasa a recepción en el acto.

**LED y anillos de LED.** Elija otra vez el aparato en **Salida** y el
controlador mostrará lo que vale. Las teclas se iluminan para los
interruptores activados, el modo actual, VFO A o B, la memoria en uso, el
paso elegido y la baliza automática. Voice keyer, tune y PTT se iluminan
mientras se transmite o se graba. Los anillos de LED y los faders motorizados
siguen al nivel, también cuando lo cambia con el ratón. A un control que
está girando, StyXmtr lo deja tranquilo un tercio de segundo. De fábrica,
StyXmtr enciende un LED con el valor 127. Si un aparato necesita otro valor,
lo indica su plantilla. StyXmtr no controla colores.

**Plantillas.** En **Plantilla** elija una asignación lista y pulse
*Aplicar*. Sustituye toda la asignación anterior. Después la cambia como de
costumbre. Si todavía no hay nada asignado, StyXmtr elige la plantilla
adecuada al conectar el aparato, por su nombre.

Se incluyen dos plantillas. Las hemos derivado de los ajustes de fábrica de
los fabricantes y aún no las hemos probado en un aparato real. Por eso su
nombre termina en «(ungeprüft)», «sin comprobar» en alemán.

* **Behringer X-Touch Mini**: en modo estándar en el canal 11. Sus
  codificadores envían valores absolutos de fábrica. Para sintonizar,
  póngalos en relativo en el X-Touch Editor y después cambie el tipo en
  StyXmtr.
* **Korg nanoKONTROL2**: en modo CC en el canal 1. Los LED siguen a StyXmtr
  solo cuando el modo de LED está en *External* en el Korg Kontrol Editor.

Su propia asignación la guarda como plantilla: escriba un nombre y pulse
*Guardar*. Queda como archivo JSON en la carpeta `MIDI` junto a
`StyXmtr.ini`, es decir, en `~/StyXmtr/MIDI`. Desde allí puede pasarla a
otros. Si una plantilla propia lleva el nombre de una incluida, vale la
propia. El formato del archivo está en `docs/RIGCTLD.md`.

Sin controlador puede probarlo con un cable MIDI virtual, como loopMIDI en
Windows o el bus IAC en el Mac, y un teclado en pantalla como VMPK.


### 9.5 Logitech MX Creative Console

El keypad y el dialpad de la Logitech MX Creative Console manejan StyXmtr de
dos maneras. Usted elige cuál:

* **Directamente en StyXmtr**, sin software de Logitech. Funciona en la
  Raspberry Pi, en Windows y en macOS. Los controles se asignan en la página
  *Consola* de los ajustes (apartado 9.5.1).
* **A través de Logi Options+ y el plugin de StyXmtr**, en Windows y macOS
  (apartado 9.5.2). Es el camino para el Loupedeck CT y Live.

Las dos cosas a la vez no funcionan. Cada giro del mando llegaría dos veces,
una por el plugin y otra por StyXmtr.

#### 9.5.1 Directamente en StyXmtr

El keypad va con su cable USB. Empareje el dialpad una vez en los ajustes
Bluetooth del sistema; después StyXmtr lo encuentra solo. En la Pi, el script
de instalación prepara los derechos necesarios (apartado 2.3).

En *Ajustes > Consola* marque **Usar la MX Creative Console directamente, sin
Logi Options+**. En la Pi viene marcada de fábrica, en Windows y macOS no.
Debajo ve si el keypad y el dialpad están conectados y qué pulsó o giró por
última vez.

![Ajustes, página Consola.](images/es/settings_console.png)

La imagen muestra los dos aparatos desde arriba, tal como están delante de
usted. Las nueve teclas de imagen llevan las mismas imágenes que el keypad.
Asignar funciona así:

1. Haga clic en la imagen sobre una tecla, el mando grande, el rodillo o una
   de las cuatro teclas del dialpad. O púlsela o gírela en el aparato: se
   ilumina un momento en amarillo en la imagen y queda elegida. Debajo lee
   qué control es y qué hace ahora.
2. Elija la función. El menú está ordenado por grupos como *VFO*,
   *Recepción*, *Transmisión* o *Modo*. Cada grupo se abre hacia la derecha.
   Para el mando y el rodillo solo ofrece funciones de giro, para las teclas
   solo funciones de tecla.
3. Pulse **Asignar**. O pulse **Aprender** y después, en el aparato, la tecla
   o el mando que debe recibir la función. Si el control no sirve para la
   función, StyXmtr lo dice y sigue esperando.

«– libre –» vacía de nuevo un control.

**Páginas**: Las teclas de imagen tienen hasta ocho páginas. Las dos teclas
pequeñas abajo a la izquierda del keypad cambian de página, igual que las
flechas de la imagen y la lista **Página**. La última página de la lista está
siempre vacía: lo que asigne allí se convierte en una página nueva. El dialpad
es igual en todas las páginas.

**Plantillas**: De fábrica está lista *StyXmtr de fábrica*. El mando grande
sintoniza con VFO-DYN, el rodillo con su propio paso. Las teclas de imagen
llevan memorias, NR, A/B, bandas y volumen; la página 2, Modo, Filtro, HW AGC y
los pasos fijos. Guarde su propia asignación con un nombre; va a la carpeta
`StyXmtr/Console`, junto a `StyXmtr.ini`. **Aplicar** sustituye toda la
asignación por la plantilla elegida.

Las teclas se comportan como con el plugin (apartado 9.5.2):

* **Memoria**: una pulsación corta recupera, mantener medio segundo guarda
  allí frecuencia, modo, filtro, NR y SQL.
* **Manipulador de voz M1 a M8**: una pulsación corta reproduce, mantener
  graba.
* **RIT y XIT**: una pulsación corta conmuta, mantener pone el desplazamiento
  a 0.
* **MR1 a MR8**: la tecla *sí/no* muestra la frecuencia y se ilumina mientras el
  receptor Memory está encendido. Mantenerla medio segundo guarda el VFO. La tecla *audio sí/no* muestra ON u OFF.
* **PTT (mantener)** transmite mientras la tecla está abajo. **PTT
  (enclavado)** transmite con la primera pulsación y recibe con la segunda.
  Ambos vuelven a recepción como muy tarde con el temporizador PTT (sección 10).
* Los interruptores se iluminan en naranja mientras están activos; transmitir
  y Tune, en rojo.

**VFO-DYN** en el mando grande sintoniza en pasos de 1 Hz a 1 kHz según la
velocidad de giro, como en el plugin: despacio 1, 2, 5 o 10 Hz, más rápido 25,
50 y 250 Hz, girando a fondo 500 Hz y 1 kHz. Al soltar, el paso vuelve
escalón a escalón a 1 Hz. Al girar hacia atrás vale enseguida 1 Hz.

**Logi Options+ en el mismo ordenador**: Mientras Options+ funcione, StyXmtr
no toca la consola y muestra un aviso en la página. Options+ sigue
funcionando en segundo plano aunque su ventana esté cerrada. Tiene entonces
dos opciones:

* **Detener Options+**: El botón del aviso termina los servicios de Options+,
  y StyXmtr toma el control enseguida. Con ello también se apaga el plugin de
  StyXmtr en Options+. Tras reiniciar el ordenador, Options+ vuelve a
  funcionar y StyXmtr le devuelve la consola.
* **Quedarse con Options+**: Desmarque la casilla y trabaje con el plugin como
  en el apartado 9.5.2.

#### 9.5.2 A través de Logi Options+ y el plugin

Con un plugin maneja StyXmtr desde el keypad y el dialpad de la Logitech MX
Creative Console, y también desde un Loupedeck CT o Live. Funciona en Windows
y macOS. En la Raspberry Pi no, porque Logitech no ofrece allí su software.
Para ello deje sin marcar la casilla de *Ajustes > Consola*.

Necesita tres cosas:

1. **Logi Options+** de Logitech. Con él configura la consola de todos modos,
   y trae el Logi Plugin Service, que carga los plugins.
2. **El plugin** `StyXmtr_<versión>.lplug4` del release de StyXmtr. Un doble
   clic en el archivo lo pasa a Logi Options+, que lo instala tras preguntar.
   Un plugin más nuevo se instala igual, sobre el anterior.
3. **La salida rigctld** de StyXmtr, en *Ajustes > Interfaces*. Por ella habla
   el plugin con StyXmtr, en el mismo ordenador, en `127.0.0.1:4532`.

En Logi Options+ elija la consola y después el plugin StyXmtr. Las acciones
están en inglés y agrupadas, por ejemplo *VFO*, *Receive*, *Transmit*,
*Audio*, *Scope*, *Memory* y *Voice keyer*. Arrástrelas a teclas y mandos. Si
StyXmtr no está en marcha o la salida está apagada, las teclas quedan grises
y los mandos muestran «offline».

**En un mando giratorio** van *VFO*, *VFO-DYN*, los niveles como *Volume*,
*Squelch* o *Power* y las selecciones como *Mode*, *Band* o *Filter*. *VFO* y
*VFO-DYN* se comportan como se describe en el apartado 9.4: *VFO* con paso
propio, al pulsar el mando cambia el paso, *VFO-DYN* de 1 Hz a 1 kHz según la
velocidad de giro. En un nivel, pulsar el mando conmuta el interruptor
correspondiente, por ejemplo *Volume* el silencio de audio y *NR level* la
reducción de ruido.

**En una tecla** van:

* los interruptores, por ejemplo *NR (switch)* o *Split (switch)*. Se
  iluminan en naranja mientras están activos, *TX tune* en rojo.
* las selecciones con *(next)*, por ejemplo *Mode (next)*. Cada pulsación
  toma el valor siguiente y la tecla lo muestra.
* botones como *VFO A*, *A = B*, *Band up*, *USB*, *VFO STEP UP* o *Beacon
  auto*. El modo actual, el VFO y el paso elegido se iluminan.
* **Memory 1 a 10**: una tecla ocupada muestra «M1» y debajo la frecuencia,
  como encima de la cascada. Una pulsación corta recupera, mantener medio
  segundo guarda allí frecuencia y modo.
* **Voice keyer M1 a M8**: una pulsación corta reproduce, mantener medio
  segundo empieza la grabación, la siguiente pulsación la termina. Rojo
  mientras se transmite o se graba.
* *AF-Set 1* y *AF-Set 2* del grupo *Audio* cambian altavoz y micrófono y se
  iluminan en naranja mientras rige su juego. Necesitan el plugin 0.49.
* *AF UP* y *AF DOWN* para el volumen en pasos de 5 %, *TX Tune sine*,
  *two-tone* y *pulse* para tune con una señal fija (otra pulsación lo
  detiene).
* **PTT (hold, key)**: solo transmite mientras la tecla está pulsada. Si se
  pierde la liberación, StyXmtr suelta el PTT por sí mismo tras un segundo
  sin señal de vida, también si se corta la conexión, y como muy tarde tras
  120 segundos. Este límite lo trae el propio plugin. Si el temporizador PTT de la sección 10 es más corto, rige este.
* **PTT (latch, key)**: la primera pulsación transmite, la segunda recibe. Si
  StyXmtr ya está transmitiendo, una pulsación vuelve a recepción. En lugar de los 120 segundos rige el temporizador PTT (sección 10). Si el plugin u Options+ fallan, StyXmtr pasa a recepción tras un
  segundo sin señal de vida. Hace falta el plugin 0.32 o posterior.

Las teclas mantenidas se repiten como en el controlador MIDI: paso arriba y
abajo, volumen, memoria arriba y abajo, tamaño de paso y banda.

### 9.6 Programas de CW y decodificadores de CW

Si manipula su CW desde un programa propio, como MorseKeyer, o quiere que un
decodificador lea en paralelo, use los modos **CW-D** y **CW-R-D**. Están en la
lista **Modo** junto a CW y CW-R.

La recepción funciona como en CW y CW-R: CW-D escucha en la banda superior,
CW-R-D en la inferior. El audio llega al programa sin procesar, como en USB-D,
es decir, sin reducción de ruido, ecualizador ni AF Mute. También aquí un nivel
fijo sustituye al volumen, con sus propios campos **Nivel** bajo salida y
entrada en la parte *Datos CW*, 0 dB de fábrica. Los reguladores de los
juegos AF no actúan. Al cambiar a CW-D o CW-R-D, StyXmtr desactiva RIT, XIT y
SQL. Después puede volver a activar RIT y XIT. El apartado 9.8 explica qué más
cambia.

StyXmtr transmite el tono que entrega el programa y desplaza la frecuencia de
transmisión según el tono de CW. Si el programa genera su tono con el mismo
tono que StyXmtr, la portadora queda exactamente en la frecuencia mostrada.
Esto usa la vía normal de transmisión, por eso CW funciona también en QO-100.
El PTT se acciona como en USB-D, con el botón PTT o por rigctld (apartado 9.3).
En estos modos la VOX no manipula.

Las tarjetas de sonido se eligen en *Ajustes > Audio*, en la parte *Datos CW*:
*Salida al programa de CW* y *Entrada del programa de CW*. Están separadas de
la vía de datos para USB-D y LSB-D, así WSJT-X y el programa de CW tienen cada
uno su propio cable virtual. Si los campos se quedan en «igual que el
altavoz» e «igual que el micrófono», CW-D usa altavoz y micrófono.

Por rigctld, StyXmtr informa CW-D como `CW` y CW-R-D como `CWR`. Si un programa
cambia a `CW` por rigctld, StyXmtr pasa al CW normal.

Solo para leer no necesita un programa aparte: StyXmtr lleva un decodificador de
CW incorporado, vea el apartado 5.9.

### 9.7 Libro de guardia con Log4OM

StyXmtr no lleva libro de guardia. De eso se encarga un programa de registro
como Log4OM 2. Lee la frecuencia y el modo por la misma salida rigctld que
WSJT-X. Cada QSO que anote en Log4OM recibe así la frecuencia, la banda y el
modo de StyXmtr, sin teclear nada.

En StyXmtr active la salida rigctld en *Ajustes > Interfaces* (apartado 9.1).
En Log4OM proceda así:

1. Abra *Settings > Program configuration > CAT Interface*.
2. Elija **Hamlib** como interfaz y marque **Auto start CAT**.
3. Guarde con *Save and apply*.
4. Abra *Connect > CAT > Show CAT interface*. Elija **NET rigctl** como
   equipo, introduzca `127.0.0.1:4532` como dirección y conecte.

Si abajo en Log4OM se enciende la luz verde de CAT y arriba aparece la
frecuencia de StyXmtr, la conexión funciona. Gire el VFO en StyXmtr y Log4OM
le sigue.

Log4OM y WSJT-X pueden usar la salida rigctld a la vez. StyXmtr atiende a cada
programa por su propia conexión.

Conviene saber dos cosas. La salida solo escucha en este ordenador, así que
Log4OM tiene que funcionar en el mismo PC que StyXmtr. Además, Log4OM puede
arrancar su propio rigctld para Hamlib. Si este ya ocupa el puerto 4532,
StyXmtr indica que el puerto está ocupado, o Log4OM no encuentra ningún
equipo. En ese caso arranque StyXmtr con `--rigctld-port 4533` e introduzca
`127.0.0.1:4533` en Log4OM.


### 9.8 Qué cambia en USB-D, LSB-D, CW-D y CW-R-D

En USB, LSB y CW, StyXmtr prepara el audio para su oído y su voz. Un
decodificador necesita lo contrario. Evalúa justo los detalles finos que
modifica una reducción de ruido o un compresor. Por eso, en los cuatro modos con
la **D**, StyXmtr quita de en medio todo lo que solo sirve a la voz. La banda
lateral y la frecuencia son las mismas que en USB, LSB, CW y CW-R.

#### Recepción: del Pluto al programa

| Etapa | USB, LSB, CW, CW-R | USB-D, LSB-D | CW-D, CW-R-D |
|---|---|---|---|
| HW AGC del Pluto | según ajuste | se apaga al cambiar | se apaga al cambiar |
| Filtro | según ajuste | al cambiar FIL 0, de 100 a 3600 Hz | al cambiar FIL 0, 500 Hz en torno al tono de CW |
| Corrección de baliza en QO-100 | inmediata | alineada en el tiempo, el audio llega 0,15 s más tarde | inmediata |
| Auto notch | en USB y LSB | no actúa | no actúa |
| DSP AGC | según ajuste, con Auto medio, en CW con tiempos propios | al cambiar Auto, lento | al cambiar Auto, lento |
| NR | según ajuste | no actúa | no actúa |
| Silenciador | según ajuste | se apaga al cambiar | se apaga al cambiar |
| Volumen | regulador *AF* | nivel fijo *Datos* | nivel fijo *Datos CW* |
| AF Mute, RX Mute | actúan | no actúan | no actúan |

**HW AGC:** Con *HW AGC Off* vale la **Ganancia RF** fija de la sección Recepción. Así,
una señal fuerte en algún punto de la banda no hunde toda la recepción. Detrás
del filtro sigue funcionando el **DSP AGC** de StyXmtr. Mantiene el audio en
el margen que la tarjeta de sonido maneja bien y, tras una señal fuerte, se toma
su tiempo antes de volver a subir. Sube o baja a la vez todas las señales del
filtro, así que la distancia entre ellas no cambia. Si no quiere
ningún control, póngalo en *DSP AGC Off* después de cambiar (apartado 5.5).

**Filtro:** En USB-D y LSB-D es lo bastante ancho para que el programa vea de una
vez todo el margen de audio habitual. En CW-D y CW-R-D sigue siendo estrecho. Con
el tono de CW de fábrica, 600 Hz, el programa oye de 350 a 850 Hz.

**Corrección de baliza:** El apartado 9.1 explica por qué USB-D y LSB-D esperan
0,15 s. En CW-D y CW-R-D no existe esa espera.

**RX Mute:** En QO-100 el programa recibe el audio también mientras usted
transmite. Oye, por tanto, su propia señal a través del satélite. En las bandas
directas la recepción queda muda al transmitir, como siempre.

Lo que StyXmtr ajusta al cambiar puede modificarlo después a mano, por ejemplo
elegir un filtro más estrecho o activar el HW AGC. Al volver al modo anterior rigen
de nuevo sus valores previos de HW AGC, DSP AGC, filtro, NR, Auto notch, silenciador y AF. Lo
que haya cambiado ahí en el modo de datos, StyXmtr no lo recuerda. Si solo pasa
de un modo D a otro, todo queda como está.

**Por TCI** valen los dos niveles TCI del apartado 9.1 en lugar de los campos
*Nivel*.

#### Transmisión: del programa al Pluto

| Etapa | USB, LSB | USB-D, LSB-D, CW-D, CW-R-D |
|---|---|---|
| Fuente | micrófono, Voice-Keyer, Recording | entrada del programa |
| Mic NR, +20 dB, ecualizador, MIC, Mic Mute | según ajuste | no actúan |
| VOX | según ajuste | no conmuta |
| Nivel | regulador *MIC* | nivel fijo bajo la entrada |
| High-pass, presencia, compresor, recorte | según ajuste | apagados |
| Ancho de banda de transmisión | *TBW* | siempre de 100 a 2800 Hz |
| ALC y limitador | actúan | actúan |
| Roger beep, CW ID | según ajuste | no se transmiten |
| PWR, temporizador de PTT | actúan | actúan |

**Ancho de banda de transmisión:** En USB-D y LSB-D la recepción llega hasta
3600 Hz, pero la transmisión solo hasta 2800 Hz. En el programa verá, por tanto,
también señales en cuya frecuencia de audio no puede contestar. Sitúe su tono de
transmisión entre unos 200 y 2700 Hz. Si la otra estación está más arriba,
corrija el VFO.

**ALC y limitador** protegen el transmisor de la sobremodulación. Con datos
deberían tener lo menos posible que hacer, porque cada intervención deforma la
señal, y una señal sobremodulada se ensancha. Si al transmitir se mueve el
instrumento **ALC**, el audio está demasiado fuerte. Baje entonces el nivel en el
programa o el campo **Nivel** bajo la entrada. Aunque el ALC no se mueva, quédese
un poco por debajo del nivel máximo. Tenga en cuenta que un audio más bajo reduce
también la potencia, porque PWR se refiere al nivel completo.

**Otros sonidos:** Lo que llega a la entrada sale al aire. Use por eso un cable
virtual propio; si no, los sonidos de Windows o de un navegador acabarán también
en la banda.

#### La frecuencia de transmisión en CW-D y CW-R-D

En USB-D y LSB-D la frecuencia mostrada es la portadora suprimida. Un tono de
1500 Hz queda 1500 Hz por encima en USB-D y 1500 Hz por debajo en LSB-D.

En CW-D y CW-R-D, en cambio, StyXmtr muestra la frecuencia en la que está su
portadora. Para ello desplaza recepción y transmisión según el tono de CW, de
fábrica 600 Hz. Si su programa de CW entrega también 600 Hz, encaja exactamente.
Con 700 Hz queda 100 Hz desviado: por encima de la frecuencia mostrada en CW-D,
por debajo en CW-R-D.

También aquí lo que se transmite es el tono. En CW en las bandas directas,
StyXmtr manipula él mismo una portadora, con flancos suaves y 0,8 s de retención
del PTT. En CW-D y CW-R-D la velocidad y los flancos vienen del programa, y el
PTT lo acciona usted o el programa.

#### Si el programa decodifica mal

* Si indica demasiado nivel o demasiado poco, corrija el campo **Nivel** bajo la
  salida. El regulador *AF* no actúa aquí.
* Quédese ahí, si puede, en 0 dB o menos. Por encima puede intervenir un
  limitador, que mezcla las señales entre sí.
* Si ha estrechado el filtro, al programa le faltan las señales de fuera. Elija
  de nuevo FIL 0.
* Compruebe que la reducción de ruido y los efectos de sonido estén apagados
  también en el programa y en los ajustes de sonido del ordenador. StyXmtr no
  influye en ellos.

### 9.9 SSTV analógica con QSSTV

Para imágenes digitales, HamDRM ya viene integrado (apartado 7.8). Las imágenes de
SSTV analógica se envían y reciben con un programa aparte, por ejemplo QSSTV.
Como en WSJT-X, el control va por la salida rigctld y el audio por cables
virtuales. Los nombres de abajo son los de QSSTV-Experimental 10.3.1.

En StyXmtr:

1. Active la salida rigctld en *Ajustes > Interfaces*.
2. En *Ajustes > Audio*, elija un cable virtual para *Salida al programa de
   datos* y otro para *Entrada del programa de datos*. Use dos cables separados,
   uno para cada sentido.
3. Elija el modo **USB-D**, o **LSB-D** en los segmentos de banda en LSB. StyXmtr
   solo usa esos cables en los modos de datos.

En QSSTV abra *Options > Configuration*:

1. En la página *CAT*, marque **Enable Hamlib Cat Interface**.
2. Elija **Hamlib NET rigctl** como *Radio Model*.
3. En *Serial Port/Host*, borre lo que haya y escriba `127.0.0.1:4532`, sin
   `http://`. El campo parece una lista desplegable, pero se puede escribir en
   él. La velocidad, la paridad y el handshake no importan aquí.
4. Ponga *PTT Control via* en **CAT (Data port)**.
5. Pulse **Restart CAT Interface**.
6. En la página *Sound*, elija los mismos cables que en StyXmtr. La salida de
   StyXmtr es la entrada de QSSTV y viceversa.

Las entradas de la página *Frequencies* de QSSTV cambian también el modo. Elija
allí `PKTUSB`, que en StyXmtr es USB-D, y `PKTLSB` para LSB-D. Con `USB`, StyXmtr
sale del modo de datos y vuelve al micrófono.

#### Si QSSTV no se conecta

* **Invalid parameter:** en *Serial Port/Host* sigue habiendo un puerto serie, en
  Windows `COM1` de fábrica, o la dirección contiene una barra. Escriba
  `127.0.0.1:4532`.
* **failed to connect:** la salida rigctld está desactivada, o StyXmtr usa otro
  puerto.
* QSSTV tiene que funcionar en el mismo ordenador que StyXmtr. La salida no
  acepta conexiones de otros ordenadores.

### 9.10 Quién escucha y dónde: el StyXmtr-Reporter

En QO-100 solo se oye a quien transmite. Quien se limita a escuchar no se ve.
El StyXmtr-Reporter cambia eso: muestra qué estación escucha en qué frecuencia
del transpondedor de banda estrecha. Así, antes de llamar CQ, sabe si hay
alguien cerca. Todo está en *Ajustes > StyXmtr-Reporter*.

Comunicar y consultar son cosas distintas. Puede usar la lista y las etiquetas
sin comunicar su propia frecuencia. De fábrica, ambas cosas están desactivadas.

#### Comunicar la propia frecuencia

Introduzca primero su indicativo en *Radio*. Después marque **Comunicar la
frecuencia de recepción**. La primera vez, un aviso le explica qué se hace
público, y no se envía nada hasta que pulse **Activar**.

StyXmtr avisa poco después de conectar y luego cada 5 minutos. Si cambia de
frecuencia o de modo, envía un nuevo aviso, como máximo uno por minuto.
Mientras sigue girando el VFO, StyXmtr espera. Los cambios de menos de 100 Hz
salen con el siguiente aviso periódico. Solo cuenta el receptor principal, no
los receptores Memory.

La línea bajo la casilla indica el estado, por ejemplo «Comunicado a las
14:05 UTC». Fuera de 10489,500 a 10490,000 MHz, con el transpondedor simulado y
durante la reproducción I/Q, StyXmtr no comunica nada.

#### Lo que otros ven de usted

Son públicos su indicativo, su frecuencia de recepción, el modo y la hora del
último aviso. Cualquiera puede leerlos, en StyXmtr y en el navegador, en
<https://logrunner.dl1egl.de/StyXmtr-Reporter/>. Tenga en cuenta que un
indicativo suele llevar a un nombre y una dirección, y que la lista revela
cuándo está usted en la estación.

Si desactiva la función, desconecta la radio, sale del transpondedor de banda
estrecha o cierra StyXmtr, su entrada desaparece enseguida. Si en ese momento
no hay internet, el servidor la borra como máximo 60 minutos después del último
aviso. No hay historial: de cada indicativo solo queda el último aviso.

Encontrará más en la política de privacidad (en inglés):
<https://logrunner.dl1egl.de/en/privacy-policy/>.

#### La lista

**Mostrar la lista** cierra los ajustes y abre una ventana propia con fecha,
UTC, frecuencia en kHz, indicativo y modo. Arriba, en **Avisos de los
últimos**, elige hasta dónde se remonta la lista, de 5 a 60 minutos. Un clic en
un encabezado ordena y otro invierte el orden. Un doble clic en una fila ajusta
frecuencia y modo, pero no durante la transmisión.

Mientras la ventana está abierta, StyXmtr obtiene la lista más o menos una vez
por minuto. Abajo figura de qué hora es.

#### Los indicativos sobre la cascada

Con **Mostrar etiquetas de StyXmtr-Reporter**, los indicativos aparecen también
sobre la cascada, justo en la frecuencia en la que escucha la estación. Para
eso no hace falta tener la ventana abierta, basta con la radio conectada. Un
clic ajusta frecuencia y modo; durante la transmisión está bloqueado.

Si varias estaciones escuchan en la misma frecuencia, detrás figura el número de
las demás, por ejemplo «DL1EGL +3». Al pasar el ratón, StyXmtr las nombra con
frecuencia, modo y antigüedad del aviso. Sus memorias, sus etiquetas de
frecuencia y las demás marcas conservan su sitio. Si falta espacio, varias
estaciones se juntan en una etiqueta, o la etiqueta se omite. En la lista están
todas. Su propio indicativo no recibe etiqueta.

Cada uno introduce su propio indicativo y nadie lo comprueba. Además, una
entrada solo significa que el receptor está en esa frecuencia. Si hay alguien
delante del equipo, el Reporter no lo sabe.

#### El letrero de estado para su propia página web

¿Tiene una página web propia? Entonces puede poner en ella un pequeño letrero
que muestra si está escuchando y dónde. Con un punto verde dice, por ejemplo,
«Listening on 10 489 666 USB» (escuchando en esa frecuencia); con uno gris,
«Not listening right now» (ahora no escucha). El letrero solo existe en inglés.
Para que muestre algo, **Comunicar la frecuencia de recepción** debe estar
activado.

En las líneas siguientes, ponga su indicativo en lugar de DL1EGL, sin añadidos
como /P. Este letrero se actualiza solo cada 30 segundos:

```html
<iframe src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL"
  width="340" height="64" style="border:0;border-radius:6px"></iframe>
```

Si su página web no admite un iframe, use la imagen. Solo cambia cuando el
visitante vuelve a cargar la página:

```html
<a href="https://logrunner.dl1egl.de/StyXmtr-Reporter/"><img
  src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg"
  width="340" height="64" alt="StyXmtr-Reporter: DL1EGL"></a>
```

El aspecto claro u oscuro depende del dispositivo del visitante. Si su página web
es siempre oscura o siempre clara, fije el aspecto en la dirección. Añada
`?theme=dark` (oscuro) o `?theme=light` (claro), en el iframe justo detrás del
indicativo y en la imagen detrás de `.svg`:

```text
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL?theme=dark
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg?theme=dark
```

Si desactiva los avisos, el letrero pasa a «Not listening right now» la próxima
vez que se cargue. Si los avisos simplemente dejan de llegar, por ejemplo
porque no hay internet, tarda como máximo 11 minutos. En la lista, su
indicativo puede seguir entonces hasta 60 minutos. El letrero solo muestra lo
que ya es público. Por eso cualquier otra persona también puede ponerlo con su
indicativo.

## 10. Ajustes

*Settings*, a la izquierda de la barra de estado junto a *Connect*, abre una ventana propia.
Con los botones de arriba elige la página. Están ordenados alfabéticamente en
el idioma elegido. *Informe de errores*, *Registro* y *Acerca de* están aparte,
abajo a la derecha de la ventana. Esc cierra la ventana. StyXmtr recuerda su tamaño y posición.

Si ha escrito algo en un campo y aún no lo ha confirmado con Enter, StyXmtr
pregunta al cerrar. *Aplicar* guarda el valor como Enter, *Descartar* deja el
anterior, *Cancelar* deja la ventana abierta.
Las casillas y las listas desplegables se aplican al instante. Si ha cambiado
alguna desde que abrió la ventana, StyXmtr también pregunta al cerrar:
*Aplicar* conserva el cambio, *Descartar* restablece el estado de la apertura.

En **Apariencia** elige arriba el idioma, que cambia al instante, y debajo el
diseño (oscuro, claro o como el sistema). Todos los números se rigen por el idioma, por ejemplo si los decimales van tras una coma o un punto. Las frecuencias de la indicación grande, de debajo del bandscope y del pie de la ventana separan siempre los miles con un espacio. Los nombres de archivo y los registros se quedan como están. Bajo el título **Bandscope** ajusta las **Filas para anuncios DX** sobre la cascada y la **Altura del bandscope**.

En **Ventana principal** elige un layout. StyXmtr trae tres layouts estándar: **Layout StyXmtr Def#1** pone todas las áreas una debajo de otra. **Layout StyXmtr Def#2** y **Layout StyXmtr Def#3** muestran arriba, bajo la cascada, una vista y debajo los controles; más en el apartado 4.5. Una instalación nueva empieza con Def#2.
Cada layout guarda por separado **Pantalla completa**, **Fila de paneles 1**, **Fila de paneles 2**, los dos órdenes y **Modos en el menú Modo**. Lo
que ajuste ahí vale para el layout elegido en ese momento, y si cambia de
layout, cambian también estos ajustes.

Además de los tres layouts estándar puede crear los suyos. Un layout abarca todo lo que ajusta en la página **Apariencia**; solo **Idioma**, **Tema de color**, los ajustes de **Vista fina** y los tres ajustes de **Receptores Memory** valen siempre para todos. También le pertenecen las columnas de **User-Btn**. Los layouts estándar son fijos: mientras uno de ellos está activo, los ajustes de la página aparecen en gris y una línea en naranja explica por qué. Si aun así hace clic en un ajuste gris, aquí o en la página **User-Btn**, se abre un aviso de que primero tiene que crear una copia propia. **Crear copia** le lleva directamente al campo del nombre bajo la selección. Para cambiar algo, escriba un nombre bajo la selección y pulse **Guardar**. StyXmtr crea entonces una copia del layout elegido con ese nombre y cambia a ella. Funciona como los presets del ecualizador. A partir de ahí su layout guarda cada cambio al instante. Si elige un layout en la lista, sus ajustes valen enseguida. **Guardar** con el nombre de un layout propio lo sobrescribe, **Borrar** elimina el layout propio elegido y vuelve a valer el layout estándar de su forma básica, Def#1 o Def#2. Los layouts estándar no se pueden sobrescribir ni borrar. En el siguiente inicio vale el layout elegido al salir.

Cuando el puntero del ratón está sobre el bandscope grande, StyXmtr muestra a
su lado la frecuencia a la que sintonizaría un clic. En **Frecuencia en el
puntero del ratón** elige la precisión: 1 Hz, 10 Hz, 100 Hz, 1 kHz, 10 kHz o
100 kHz. Un clic encaja entonces en ese paso y redondea hacia arriba o hacia
abajo al valor más cercano. Con 1 kHz, 10.489.751,600 kHz pasa a ser
10.489.752,000 kHz. **Apagado** oculta la indicación y un clic sintoniza al
hercio, como antes. De fábrica está en «Activado, pasos de 1 Hz».

El **Área de estado** está entre el Bandscope y la indicación grande de frecuencia y muestra de un vistazo lo que está ajustado. En la primera línea están AF-Set 1 y 2, AF Mute, RX Mute, Mic Mute, Mic NR y EQ, luego banda y modo, después filtro, NR, Auto notch, HW AGC y SQL y, al final, tantos receptores Memory como haya ajustado en **Receptores Memory**. En la segunda línea siguen Record e IQ Record, luego PTT, VOX, Roger beep y CW ID, después QTOC y, al final, VFO A y VFO B, Split, RIT y XIT con su desplazamiento, Auto-VFO y Auto-RIT. Un punto separa los grupos. Si la ventana es estrecha, la línea se parte. Lo que está activado aparece claro, lo desactivado en gris. Lo silenciado aparece en naranja, una grabación en curso y PTT al transmitir en rojo y el decodificador QTOC en verde. Un receptor Memory solo cuenta como activado mientras está encendido. Si retiene el audio, aparece en verde. Elija **Estado**, **Interactivo** o **Apagado**. Con **Interactivo**, cada nombre va en un pequeño marco que se vuelve azul en cuanto la función se activa. Los mosaicos se pueden pulsar; conmutan como el botón de la función. Si una función tiene varios valores, cada clic pasa al siguiente y, tras el último, se vuelve a empezar. Esto vale para banda, modo, filtro, HW AGC y SQL. Un receptor Memory ocupado pasa de apagado a encendido, luego a audio retenido y de nuevo a apagado. **PTT** transmite con el primer clic y termina con el segundo. Lo que no es posible en ese momento no reacciona al clic. Con **Estado**, el área solo muestra. El área de estado forma parte del diseño. En los tres diseños estándar está apagada; puede activarla en una copia propia. Así su diseño habitual no se desplaza.

Bajo el título **Columna de mando** vienen **Medidores**, **Medidores de nivel** e **Inercia de los medidores**. La sección 4.2 explica qué hacen Medidores, Medidores de nivel e Inercia. Después vienen **Pantalla completa**, **Fila de paneles 1**, **Fila de paneles 2**, **Orden de la columna izquierda** y **Orden de la columna derecha**.

**Pantalla completa** ocupa toda la pantalla, sin barra de título. Con la
casilla **StyXmtr arranca en pantalla completa** marcada, StyXmtr arranca así.
La tecla **F11** la activa y desactiva en cualquier momento, pero solo para la
sesión en curso. No cambia la casilla. **Esc** también sale de la pantalla completa. Después
StyXmtr queda siempre en la ventana normal con su último tamaño, aunque antes estuviera maximizada. Como
en pantalla completa falta el botón de cerrar, aparece abajo a la derecha en la barra de estado el botón **Exit**. Pregunta antes de salir, igual que
**Ctrl+Q** (Cmd+Q en el Mac). Si StyXmtr está transmitiendo, primero se suelta
el PTT.

Con **Fila de paneles 2: Solo un panel a la vez** los botones de Audio a
Voice-Keyer se comportan como las teclas de emisora de una radio antigua: al
pulsar uno, salta el anterior. Así solo hay un panel de esta fila abierto, y un
segundo clic en el mismo botón lo cierra. Vale también para MIDI y la consola. En Def#1 la casilla está desmarcada, y
entonces se pueden abrir tantos como quiera. En Def#2 y Def#3 está marcada. Si la marca con varios abiertos,
se queda abierto el de más arriba.

Con **Fila de paneles 1: Solo un panel a la vez** pasa lo mismo con los indicadores Sinc. baliza, Detalle, Baliza MM y Gráfico del S-meter. Sin marcar, todos los indicadores abiertos quedan uno debajo de otro. En Def#1 la casilla está desmarcada, en Def#2 y Def#3 marcada.

En **Modos en el menú Modo** decide qué modos ofrece la lista **Modo** de la
barra lateral. Los modos desmarcados solo desaparecen ahí; por MIDI y rigctld
siguen disponibles. El modo actual siempre permanece en la lista.

Justo debajo está la casilla **Mode Follow Bandplan**. Ajusta el modo según el plan de
banda (apartado 5.1) y vale para todos los layouts.

Al final de la página está el encabezado **Receptores Memory**. En **Número de receptores Memory** elige cuántos receptores muestra la columna del borde izquierdo, de 1 a 8, siempre a partir de MR1. El número pertenece al layout: Def#1 y Def#3 muestran dos, Def#2 muestra cuatro. En **Cable de audio virtual** puede dar a cada receptor mostrado un cable propio hacia otro programa (apartado 6.4). Con dos receptores en la columna, aquí también hay dos campos. Debajo ajusta a la vez los pequeños bandscopes de todos los receptores Memory: **Nivel ref.** sube o baja la curva (−40 a +40 dB), **Rango** fija cuántos dB muestra la altura (20 a 120 dB) y **Reparto espectro | cascada** reparte la altura entre el espectro arriba y la cascada abajo (15 a 85 %). De fábrica valen 0 dB, 60 dB y 38 | 62 %, como en la vista de detalle. Estos tres valores no pertenecen a ningún layout y también se pueden cambiar en un layout estándar.

Las columnas junto a la cascada están divididas en grupos. Cada grupo tiene un título con ▾ o ▸: Medidores, Band/Mode, Recepción (Filter hasta SQL), VFO (entrada de frecuencia hasta Auto-RIT), Audio (AF-Set 1 hasta Mic Mute) y Transmit (VOX hasta PTT). Un clic en el título pliega el grupo o lo vuelve a abrir, así oculta lo que no necesita en ese momento. StyXmtr recuerda qué grupos están abiertos. En la forma básica de Def#1 también la Fila de paneles 1 y la Fila de paneles 2 reciben su propio título y se pueden plegar.

Con **Orden de la columna izquierda** y **Orden de la columna derecha** fija lo que aparece en las dos columnas junto a la cascada. Cada columna tiene siete posiciones, la 1 arriba. A la izquierda están fijos los números, y al lado de cada uno elige de una lista: Medidores, Medidores RX, Medidores TX, Medidores de estado, Band/Mode, Recepción, VFO, Audio, Transmit, GPO, en la forma básica de Def#1 además Fila de paneles 1 y Fila de paneles 2, y luego Clock Local, Clock UTC, Indicativo y Receptores Memory. Con **–** una posición queda libre, y los grupos de debajo suben.

En una columna cada grupo está solo una vez. Si elige un grupo que ya está en otra posición de la misma columna, los dos intercambian sus posiciones. El mismo grupo sí puede estar a la vez a la izquierda y a la derecha, por ejemplo VFO a ambos lados. Los dos muestran entonces lo mismo, y un clic en el encabezado pliega el grupo en ambos lados. Los receptores Memory existen solo una vez: si los elige en una columna, desaparecen de la otra.

Cada layout estándar trae su propia ocupación. En Def#1 y Def#2 la columna derecha tiene 1 Clock UTC, 2 Medidores, 3 Band/Mode, 4 Recepción, 5 VFO, 6 Audio, 7 Transmit. A la izquierda, Def#1 tiene Indicativo, Receptores Memory, Fila de paneles 1 y Fila de paneles 2; Def#2, Clock Local y los receptores Memory. Def#3 reparte los medidores en ambos lados: a la izquierda Indicativo, Medidores RX, Band/Mode, Recepción y Receptores Memory, a la derecha Medidores TX, VFO, Audio y Transmit. El orden vale para Clásica y para Grupos.

**Medidores RX** muestra solo AF, Nivel, S y S/N, **Medidores TX** solo ALC, MIC, PO y PTT. Los dos están siempre, aunque los medidores conmuten por lo demás entre recepción y transmisión. **Medidores de estado** muestra Baliza, FPGA y RF. Así puede poner, por ejemplo, los medidores de transmisión en la columna izquierda y los de recepción en la derecha.

**Clock UTC** muestra la fecha y la hora en UTC al minuto, por ejemplo «2026-12-13  21:47  UTC». Así nunca acaba una hora equivocada en el libro de guardia. **Clock Local** muestra la hora local de su ordenador e indica también la diferencia con UTC, por ejemplo «13/12/2026  22:47  UTC+1». Puede colocar uno de los dos relojes o los dos, también uno debajo del otro. **Indicativo** muestra su indicativo con la misma letra y el mismo tamaño que la hora: el que puso en Radio y, si no hay ninguno, el de su registro. Con *Grupos* los tres tienen, como los demás, un encabezado para plegarlos.

La columna izquierda se pliega con el botón **<** a la izquierda sobre el Bandscope y se despliega con **>**. Si en la columna izquierda no hay nada, desaparecen la columna y el botón.

![Ajustes, página Apariencia.](images/es/settings_display.png)

En **Audio** elige un altavoz y un micrófono para **Juego AF 1** y **Juego AF
2** (apartado 4.1). Debajo está la vía de datos para USB-D y LSB-D con un nivel fijo para salida y entrada
(apartado 9.1). Si está en «igual que el altavoz» o «igual que el micrófono», sigue al
juego AF activo.
Por separado elige ahí las tarjetas de sonido y los niveles para CW-D y CW-R-D
(apartado 9.6).

Si conecta o desconecta una tarjeta de sonido con StyXmtr en marcha, lo nota
en 2 segundos como mucho. No hace falta reiniciar. Las listas de selección
muestran enseguida la nueva situación, y la barra de estado indica durante
8 segundos cuál de sus tarjetas se desconectó o se conectó. Si desaparece el
altavoz elegido, StyXmtr sigue sonando por el predeterminado del sistema y
vuelve a él en cuanto está de nuevo. El micrófono no tiene sustituto: mientras
falte, la transmisión queda bloqueada hasta que vuelva a estar conectado. Si
lo desconecta durante una transmisión, StyXmtr suelta el PTT al instante. Los
demás cambios esperan a que termine la transmisión.

Debajo, en **Grabaciones (Recording)**, fija la carpeta de las grabaciones y
si se guardan como WAV o MP3 (apartado 7.7). Para I/Q elige allí 16 o 32 bits
y si StyXmtr divide la grabación en partes de 1 o 2 GB.

En **Radio** está arriba la **radio** en uso con su conexión
(apartado 3.1).

![Ajustes, página Radio, con la radio arriba.](images/es/settings_trx.png)

Debajo está el grupo **Pluto**. Reúne lo que StyXmtr ajusta en el propio aparato,
en este orden: corrección del reloj, frecuencia de muestreo, potencia máxima, modo
2R2T, calibrar la recepción y búfer de transmisión. Debajo está el grupo
**StyXmtr**. Lo que contiene actúa solo dentro de StyXmtr o a través de la
frecuencia del LO que StyXmtr le da al Pluto. StyXmtr guarda todos los valores de
estos dos grupos para cada radio por separado.

La **corrección del reloj** ajusta el reloj de referencia del Pluto. De este
único reloj el Pluto deriva la recepción, la transmisión y la frecuencia de
muestreo; si su cristal se desvía, recepción y transmisión se desvían juntas.
Usted introduce la corrección en ppm, de −100 a +100. En QO-100, 1 ppm supone
unos 0,74 kHz en recepción y 2,4 kHz en transmisión. Con el Pluto conectado, el
campo muestra lo que hay ahora en el Pluto, aunque lo haya escrito otro
programa. La línea de debajo muestra el mismo valor en hercios. El Pluto
conserva una corrección hasta que se queda sin corriente, es decir, hasta que
usted lo desconecta del USB y de la fuente de alimentación.

StyXmtr escribe un valor cambiado en la próxima conexión. Si el Pluto está
conectado, StyXmtr se reconecta brevemente para ello, nunca en mitad de una
transmisión. Con la casilla **Beim Verbinden anwenden** (aplicar al conectar),
StyXmtr escribe su valor en cada conexión, también 0. Así siempre vale su
valor, sea cual sea el programa que se usó antes. Si marca la casilla mientras
el campo muestra un valor del Pluto, StyXmtr adopta exactamente ese valor. El
Pluto trabaja en hercios enteros; por eso, después de escribir, el campo
muestra un valor redondeado a unos 0,025 ppm.

Si el reloj interno se aparta más de 100 ppm de 40 MHz, StyXmtr no transmite,
porque la frecuencia de transmisión quedaría muy lejos. Si el Pluto está
enganchado a una referencia externa, por ejemplo un GPSDO, aquí va 0. Una
corrección desajustaría la referencia precisa, y la línea bajo el campo lo
indica. La corrección del reloj no es lo mismo que el offset RX. El offset RX
compensa sobre todo el desvío del LNB y solo actúa dentro de StyXmtr; la
corrección del reloj actúa en el propio Pluto. Si usa ambos, corrija primero
el reloj y determine después de nuevo el offset RX.

La **Frecuencia de muestreo** fija la velocidad a la que muestrea el Pluto, para
recibir y transmitir. La cascada muestra un 80 % de ella. Puede elegir 0,768
MS/s (económica), 1,344 MS/s (estándar), 2,304 MS/s (amplia) y 3,072 MS/s (muy
amplia). Económica alivia un ordenador débil o una conexión lenta con el Pluto.
En QO-100 la cascada ya no muestra entonces todo el transpondedor, y el LO queda
en un hueco entre las balizas en lugar de debajo. Amplia y muy amplia muestran
más de 2 m, 70 cm y las bandas superiores. Cuestan bastante más potencia de
cálculo, a menudo demasiada en la Raspberry Pi. Vacío, vale el valor de la
configuración. Una instalación nueva introduce 0,768 MS/s, porque esta
frecuencia llega completa incluso por una conexión lenta. Si el Pluto está
conectado, StyXmtr se reconecta brevemente tras un cambio, nunca en mitad de una
transmisión. Si la conexión con el Pluto no da abasto con la frecuencia elegida,
la barra inferior muestra cuánto llega. El audio se corta entonces y la baliza
no se engancha. En ese caso elija una frecuencia menor. En nuestras pruebas, un
Pluto con un adaptador de red USB antiguo en un puerto de 100 Mbit solo llegó
hasta 1,344 MS/s. Con un adaptador gigabit en un puerto gigabit, a 2,304 MS/s
llegaron casi por completo los dos sentidos; a 3,072 MS/s solo pasó un 85 %
aproximado del flujo de transmisión. Si el flujo de transmisión se corta un
momento, a nosotros nos ayudó un búfer de transmisión mayor (ver más abajo).

StyXmtr mide el flujo de transmisión del mismo modo. Si al Pluto llegan muy
pocas muestras de transmisión, la barra de estado muestra *Transmisión: el
Pluto solo recibe …*. La señal transmitida se corta entonces y se ensancha,
aunque la recepción vaya bien. También aquí ayuda una frecuencia menor. Los atascos breves del flujo de
transmisión no aparecen en la barra de estado. De vez en cuando el Pluto retiene
un bloque de transmisión algo más de 0,2 s. El búfer de transmisión lo cubre, el
flujo se recupera después y en la frecuencia no falta nada. Esos atascos solo
constan en el registro. El aviso aparece cuando llegan muy pocas muestras de
transmisión durante más de 20 s.

Si ya está ajustada la frecuencia más baja de 0,768 MS/s, no hay otra menor. La
barra de estado dice entonces que el ordenador o el enlace no da abasto, e
indica cuánto del ordenador usa StyXmtr en ese momento. Al pasar el ratón por
encima aparece también la carga de todos los programas juntos. Si el ordenador
está cargado, cierre otros programas y ponga el plan de energía en máximo
rendimiento; un portátil, enchufado a la red. Si no, la causa es el enlace:
conecte el Pluto directamente por USB o por una red más rápida. Un informe de
errores (capítulo 15) indica procesador, memoria y carga.

Sigue la **Potencia máxima**: es lo que transmite el Pluto al 100 % de PWR
y de potencia TX-Tune, de −35 a 0 dBm. Si el campo está vacío, rigen
0 dBm. Es el límite que la vía de transmisión adopta al conectar y que
después mantiene. Si el Pluto está conectado, StyXmtr se reconecta brevemente
tras un cambio, nunca en mitad de una transmisión. Junto al campo se ve qué
valor rige en este momento. Una instalación nueva introduce 0 dBm. Desde la 0.7.1b10, StyXmtr transmite más fuerte que antes con la misma potencia máxima, unos 12 dB más a 0,768 MS/s y unos 6 dB más a 1,344 MS/s y por encima. Si hay un amplificador tras el Pluto, compruebe la potencia antes de la primera transmisión.

El **modo 2R2T** está pensado para un Pluto con dos canales de recepción y
dos de transmisión; de fábrica está desactivado. El firmware del Pluto tiene
que estar en `2r2t` (`fw_setenv mode 2r2t` y reiniciar). Con la marca,
*ANT RX1/RX2* y *ANT TX1/TX2* aparecen en la barra lateral encima de Band y
Mode, y StyXmtr recuerda la elección para cada banda (apartados 5.5 y 7.2).
Sin la marca no hay elección: el Pluto recibe siempre por RX1 y transmite por
TX1, aunque antes estuviera elegido RX2 o TX2. La elección guardada por banda
se conserva y vuelve a valer en cuanto marque la casilla. Si el Pluto está
conectado, StyXmtr se reconecta un momento.

Debajo está **Calibrar la recepción**. StyXmtr mide durante aproximadamente
medio minuto la ganancia y el nivel de ruido frente al transpondedor ocupado.
La parábola tiene que estar instalada y las balizas tienen que verse. StyXmtr
corta para ello brevemente una conexión existente y la restablece después.
Nunca transmite al hacerlo. Con *Aplicar la medición*, el resultado rige a
partir de ese momento. De él dependen la indicación S/N, el silenciador y el
límite del control de audio. La medición registra también cómo cae el ruido
hacia los bordes del transpondedor, que allí es menos sensible. Así S/N calcula
en todas partes contra el ruido de la frecuencia sintonizada, y un canal libre
marca unos 0 dB también cerca del borde. Si calibró por última vez con una
versión anterior, calibre una vez más. La medición solo vale para la
frecuencia de muestreo con la que calibró. El suelo de ruido por hercio se
desplaza con los filtros de otra frecuencia. Por eso, si cambia la frecuencia
de muestreo, calibre de nuevo. Hasta entonces aparece bajo el botón un aviso
con ambas frecuencias, y el registro lo indica al conectar.
Siempre se mide en el transpondedor de QO-100. El Airspy HF+ no lo alcanza con un LNB
habitual, y StyXmtr lo indica. Con un RTL-SDR la medición solo vale si está conectado
al LNB de su parábola para QO-100.
También funciona a través de la StyXmtr-Bridge. Entonces mide el ordenador
junto al Pluto, y este PC guarda los valores y los envía en cada conexión.
Para ello, ambos ordenadores necesitan al menos la versión 0.8.4b6.

Debajo está el **Búfer de transmisión**, la reserva en el flujo de transmisión
hacia el Pluto, de 60 a 500 ms. Si la red hacia el Pluto se atasca, por ejemplo
por Wi-Fi, al Pluto se le acaban las muestras mientras transmite. Cada hueco así
abre un pequeño agujero en la señal, y la otra estación le oye distorsionado o
entrecortado. En el informe de errores sube entonces `tx_underflows`. En ese
caso aumente el valor, por ejemplo a 300 ms. Más reserva significa algo más de
retardo al transmitir. Si está vacío, rige el valor de la configuración. Si el
Pluto está conectado, StyXmtr se reconecta brevemente tras un cambio, nunca en
mitad de una transmisión. Una instalación nueva introduce 300 ms.

El grupo StyXmtr empieza con **Bandas y conversores**, con un conversor de transmisión y uno de
recepción en MHz por banda. Un campo vacío significa sin conversor. Para QO-100
aquí va el oscilador del LNB, tal como figura en el LNB, normalmente 9750, en
algunos 10000 o 10600. Si está vacío, rige el valor de la configuración. Si el
Pluto está conectado, StyXmtr se reconecta brevemente tras un cambio, nunca en
mitad de una transmisión.

Si transmite en QO-100 con un conversor elevador, introduzca su oscilador como
conversor TX. Con entrada en 70 cm suele ser 1968 MHz, en 2 m 2256 MHz. El Pluto
transmite entonces en 432 o 144 MHz, y el conversor lleva la señal a 2400 MHz. Se
sigue sintonizando y mostrando el enlace descendente, y los límites de banda y la
protección de la baliza no cambian. Si el campo queda vacío, el propio Pluto
transmite en 2400 MHz. StyXmtr rechaza los valores que no llevan a 2 m o 70 cm.

Un cambio del conversor TX deja la potencia máxima como está. Por eso, antes de la
primera transmisión, compruebe cuánta potencia necesita y soporta la entrada del
conversor y ajuste la potencia máxima en consecuencia. Si el conversor pasa a transmisión con +12 V en la línea de FI, esa
tensión no debe llegar al Pluto. La corrección por baliza solo compensa la recepción.
Si el oscilador del conversor está desviado, corríjalo con el offset TX o con QTOC.

La **Compensación de offset** ayuda a las estaciones cuya recepción o
transmisión se desvía una cantidad fija, como en SDR Console. El **Offset RX** y
el **Offset TX** se introducen en Hz, cada uno con su casilla, de −100000 a
+100000 Hz. El offset RX desplaza todo lo recibido: si la baliza aparece 500 Hz
demasiado baja, introduzca +500. Demodulador, espectro, cascada y baliza se
mueven juntos, y en QO-100 sigue viéndose todo el transpondedor. StyXmtr
transmite desplazado en el offset TX: si su señal llega 300 Hz demasiado alta,
introduzca −300. El offset TX se aplica al instante. Para el offset RX,
StyXmtr se reconecta brevemente si el Pluto está conectado.

Para el signo hay una regla sencilla: tome la **Desviación** que muestra el
área de sincronización de baliza (apartado 8.1) con el mismo signo. Si muestra
−23000 Hz, introduzca −23000. Si el campo ya tiene un offset RX, súmele la
desviación mostrada.

En QO-100, StyXmtr coloca el LO de recepción 25 kHz por debajo del
transpondedor. Así el pico de continua del Pluto queda fuera de la banda. Si el
LNB deriva durante el uso, la banda se desliza dentro de la ventana muestreada.
A 1,344 MS/s solo quedan 12,6 kHz de reserva arriba; pasado eso ya no alcanza el
borde superior de la banda. Por eso StyXmtr reajusta el LO de recepción por su
cuenta. Cuando la baliza enganchada muestra durante 3 s que quedan menos de
3 kHz de reserva arriba o abajo, StyXmtr fija el LO de nuevo, una vez. Oye un
corte breve, la baliza sigue enganchada y el registro indica el LO antiguo y el
nuevo. Mientras transmite, mientras corre QTOC o una grabación I/Q, StyXmtr
espera. Su offset RX no cambia.

Debajo está la **Corrección por baliza**, activada de fábrica. StyXmtr mide la
baliza y compensa con ella la deriva del LNB en la recepción y en la cascada. Si
el Pluto y el LNB están sincronizados con una referencia GPS, no la necesita.
Sin la marca, un enganche erróneo de la baliza, por ejemplo por interferencias o
una baliza débil, ya no puede desplazar la frecuencia de recepción. La medida
sigue: Beacon sync muestra el desplazamiento con la nota «corrección
desactivada», el S-meter mantiene la baliza como referencia S9 y la baliza MM
sigue funcionando. La marca se aplica al instante y solo a la radio elegida. En
lugar de «enganchada», la baliza muestra entonces «Corrección desactivada», con
un punto gris.

Debajo está **Nivel sin baliza**. En 2 m, 70 cm, 23 cm y 13 cm no hay baliza
que sirva de referencia. Allí rige S9 = −93 dBm según la Recomendación R.1 de
la IARU Región 1. StyXmtr estima el nivel de entrada a partir de la ganancia
de RF y de un valor nominal del Pluto. Ese valor nominal no se ha medido, y
cada Pluto se desvía un poco. Si tiene una señal de nivel conocido, ajuste
aquí la indicación en dB: si StyXmtr muestra demasiado poco, suba el valor; si
no, bájelo. La corrección se aplica al instante, de −30 a +30 dB.

Al final de la página está el grupo **Para todas las radios**. Lo que contiene
vale para todas las radios por igual: ordenadores poco potentes, indicativo,
temporizador PTT, desviación FM y FreeDV. La desviación FM se explica en el
apartado 5.5.

**Ordenadores poco potentes** tiene un solo botón, **Preset**. Está pensado para
ordenadores que StyXmtr lleva al límite, por ejemplo un portátil antiguo. Un clic
lo pone todo en la menor carga de cálculo: frecuencia de muestreo 0,768 MS/s,
Resolution coarse, todos los Memory-Receiver apagados, y también QTOC-Decode,
Transcription, CW Decoder, HamDRM, ALT-Modem y Mic NR apagados. Mic NR se apaga
solo en el AF-Set elegido. El búfer de transmisión pasa a 500 ms. Eso no ahorra
cálculo, pero da a un ordenador lento reserva contra cortes en la emisión; a
cambio, los demás le oyen un poco más tarde. Como cambia la frecuencia de
muestreo, StyXmtr se reconecta brevemente. Los Memory-Receiver conservan su
frecuencia y sus ajustes; un clic en MR1 a MR8 los vuelve a encender. No hay botón
para volver atrás. Lo que quiera recuperar, ajústelo de nuevo a mano. El preset no
toca el modo, para no interferir en un QSO en curso. Eso sí, RADE necesita
potencia de cálculo adicional.

**Indicativo** es su propio indicativo, de 3 a 10 caracteres entre letras,
cifras, / y -. QTOC lo envía en la señal de medida (apartado 7.1). Si el campo
queda vacío, StyXmtr toma el indicativo registrado, que aparece entonces en gris
en el campo.

Después viene el **temporizador PTT**, de 0 a 15 minutos, 5 de fábrica. Es lo
máximo que StyXmtr transmite seguido, sin importar quién active el PTT: el
botón, la tecla **^**, VOX, pedal, MIDI, la consola, rigctld o Tune. Después
vuelve a recepción, y la siguiente pulsación o pisada transmite de nuevo. La
barra **PTT** de los medidores muestra el tiempo restante. Con 0 el
temporizador PTT está apagado. StyXmtr deja entonces de vigilar el tiempo de
transmisión y la responsabilidad es suya. Un cambio se aplica al instante, sin
reconectar con el Pluto, también a una transmisión en curso.

Al final del todo está **FreeDV**. De fábrica, RADE y RADE V2 se quedan en el
segmento DIGI del plan de banda, de 10489,580 a 10489,650 MHz. Si el VFO sale
de él, StyXmtr cambia a USB. Marque *FreeDV en todo el transpondedor NB* y vale
todo el transpondedor de banda estrecha, de 10489,500 a 10490,000 MHz. Solo
fuera de él pasa a USB. Además, el cambio a RADE o RADE V2 ya no salta a la
frecuencia de llamada 10489,640 MHz; la frecuencia se mantiene.

**Control IO** está pensado para relés USB. StyXmtr conoce dos tipos: módulos con chip
CH340, como el LCUS-1, el LCUS-2 o el LCUS-4, y placas con un ATtiny45 (TINY45). Puede
conectar varios módulos a la vez, también de los dos tipos. Cada relé manipula un
amplificador o un secuenciador, conmuta con la conexión al Pluto o pertenece a un
botón de la ventana principal.

Todos los módulos están en una tabla, con una fila por relé. Al abrir la página y con
*Buscar*, StyXmtr mira qué hay conectado al USB y la tabla crece con ello. Eso no
activa nada; lo hace usted con la marca en *Activo*. Al fin y al cabo, un CH340
también puede estar en un manipulador CW.

- **Tipo** y **Puerto** indican qué módulo es: en el CH340 el puerto, por ejemplo
  `COM7`; en el TINY45 su número de serie de cinco caracteres. Si pone «falta», un
  módulo activo no está conectado en ese momento.
- **Cantidad** es el número de relés del módulo: 1, 2, 4 u 8. El TINY45 lo comunica él
  mismo.
- **Evento** y **Retardo** se ajustan para cada relé por separado. Varios relés pueden
  tener el mismo evento.

Si un módulo no aparece en la lista porque lleva otro chip, escriba su puerto debajo
de la tabla y pulse *Añadir*. Para el evento puede elegir:

- **PTT**: el relé se cierra para transmitir. El retardo es el tiempo desde el cierre
  hasta la potencia, de 30 a 2000 ms. Si su amplificador tarda más en conmutar, ponga
  aquí un valor mayor. Menos de 30 ms no es posible: el contacto necesita ese tiempo.
- **CONNECT**: el relé se cierra en cuanto StyXmtr está conectado al Pluto y se abre al
  desconectar. Sirve, por ejemplo, para encender la alimentación del amplificador. El
  retardo es el tiempo desde la conexión hasta el cierre, de 0 a 60000 ms.
- **GPO 1** a **GPO 8**: el relé sigue al botón de ese nombre. Así conmuta, por
  ejemplo, una antena o enciende el preamplificador. El retardo es el tiempo desde el
  clic hasta que se activa, de 0 a 60000 ms. Al apagar, el relé se suelta enseguida.
  Si asigna el mismo GPO a varios relés, un botón los conmuta todos juntos.

*Probar* cierra los relés de ese módulo medio segundo sin transmitir. Así averigua
también qué módulo está en qué puerto; para ello no hace falta la marca en *Activo*.
La prueba omite los relés que están en uso: los CONNECT mientras el Pluto está
conectado y los de un GPO encendido.

![Ajustes, página Control IO.](images/es/settings_ptt.png)

Al transmitir, primero se cierra el relé y la potencia llega solo tras su retardo. Si
varios relés PTT tienen tiempos distintos, también en módulos distintos, se cierra
primero el del más largo y la potencia espera a todos. Con 200 y 50 ms, el segundo se
cierra 150 ms después del primero. Si suelta el PTT antes, los relés se abren y no
sale potencia. Al soltar, primero el Pluto queda en silencio y luego se abren todos
los relés PTT. Así el contacto nunca conmuta con RF. El firmware PlutoDVB2 sigue
manipulando su propia salida PTT según la potencia. En red vale una lista propia,
vea el párrafo siguiente. Si cambia algo de los relés, StyXmtr vuelve a conectar y los
relés CONNECT se abren un momento. Los GPO encendidos se apagan. Si al conectar falta
un módulo con relés CONNECT, StyXmtr lo intenta de nuevo cada cinco segundos y los
demás módulos no esperan. Si falta un módulo con relés PTT, StyXmtr no transmite. Si
StyXmtr se bloquea, los relés cerrados permanecen cerrados hasta que desconecte el
módulo del USB. El Pluto en sí queda entonces en silencio. En Linux el usuario debe
pertenecer al grupo `dialout`; en la Raspberry Pi ya es así de fábrica.

En red (*Pluto a través de StyXmtr-Bridge*, apartado 3.1) el servicio conmuta
los relés de su propio ordenador, por ejemplo la Raspberry Pi junto a la
parábola. La página Control IO muestra entonces una lista propia con los
módulos de allí. Está junto a la lista de este PC y ambas quedan guardadas.
*Buscar* pregunta al servicio, así que debe estar conectado. Introduzca un
puerto a mano tal como lo llama el ordenador del servicio, en Linux por
ejemplo `/dev/ttyUSB0`. También en red un relé sigue a PTT, CONNECT o a un
botón GPO. Los botones GPO conmutan entonces solo los módulos del ordenador
del servicio, y los módulos de este PC descansan. Cuando termina la conexión
con el servicio, allí se abren todos los relés, también los de un GPO.
*Probar* cierra el relé del servicio durante 0,5 s, y para ello el módulo
necesita marcado *Activo*. Todo esto solo funciona con la StyXmtr-Bridge; el
servicio de LogRunner no conoce los relés.

Los botones de los GPO están en el grupo **GPO**, de dos en dos. De fábrica StyXmtr no
lo muestra. Elíjalo en **Apariencia**, en el orden de la columna izquierda o derecha,
o en **User-Btn** para una de las columnas de allí. Ambas cosas solo son posibles en
un layout propio, no en los tres layouts estándar. Un clic enciende, el marco azul lo
indica, y el siguiente clic apaga. Un botón sin relé queda gris.

Los GPO funcionan también sin conexión al Pluto y siguen encendidos cuando StyXmtr
vuelve a conectar. Al iniciar están siempre todos apagados, y al cerrar el programa
sus relés se sueltan. Si un relé no se puede conmutar, el botón se apaga de nuevo y la
barra de estado de abajo indica el motivo.

Las placas **TINY45** aparecen en el PC como dispositivo USB «USBRelay1», «USBRelay2»,
«USBRelay4» o «USBRelay8» y no necesitan puerto serie. Saben hacer algo que el CH340
no puede: informan de qué relés se han activado. StyXmtr lo consulta después de
manipular. Si un relé PTT no se activa, no llega potencia y StyXmtr muestra el error.
*Probar* también lee el estado. En Linux el usuario necesita acceso a `/dev/hidraw*`.
La regla udev para ello la crea `install.sh`, así que en la Raspberry Pi funciona de
fábrica. Si en *Puerto* pone «ilegible», suele faltar ese acceso.

Una nota más sobre varios CH340 en Linux: nombres como `/dev/ttyUSB0` y `/dev/ttyUSB1`
pueden intercambiarse tras un reinicio. Entonces conmutaría el módulo equivocado. En
ese caso escriba debajo de la tabla los nombres fijos de `/dev/serial/by-path/` y deje
sin marcar las filas con `ttyUSB`.

Debajo está el **pedal**. Va conectado a un adaptador USB-serie con chip FTDI y
manipula igual que el botón PTT, también en red (RemoteRig). El PC solo puede
leer las entradas CTS, DSR y DCD. RTS y DTR son salidas, y StyXmtr mantiene
ambas en «activo». Así el pedal trae su propia tensión: une RTS con CTS (DB9:
pines 7 y 8) o DTR con DSR (pines 4 y 6). Con un cable FTDI de nivel TTL, el
pedal simplemente lleva CTS a masa. Marque *PTT mediante pedal* y elija la
entrada en *Línea*. *Automático* toma el único adaptador FTDI conectado; si no,
elija o escriba el puerto (Windows `COM5`, Linux `/dev/ttyUSB1`, macOS
`/dev/cu.usbserial-…`).

*Mantener* transmite mientras el pie está sobre el pedal. *Enclavado* alterna
entre transmisión y recepción con cada pisada. En ambos casos termina como muy tarde con el temporizador PTT en *Radio* (de
fábrica 5 minutos).
Para un interruptor normalmente cerrado, marque *Invertir*. La línea de debajo
muestra en directo si el pedal está abierto o pulsado, así puede comprobar el
cableado sin Pluto. Si el pie ya está sobre el pedal al arrancar o al conectar
el adaptador, StyXmtr solo transmite después de que lo haya soltado una vez.
Si desconecta el adaptador, StyXmtr vuelve enseguida a recepción.

En **Etiquetas frec.** está la tabla de las etiquetas verdes sobre la cascada.
Cada fila tiene una casilla en **Pantalla**, la **Frecuencia** en kHz,
**Modo**, **Filtro** y **NR**, la
**Etiqueta**, es decir, la palabra corta sobre la cascada, y una **Descripción**
para el texto que aparece bajo el ratón. Puede cambiar todos los valores,
también los de las cinco filas predefinidas. **Añadir** crea una fila propia con
la frecuencia en la que está el VFO. En cuanto le ponga una etiqueta, aparece
sobre la cascada. Un clic en la etiqueta ajusta también lo que elija en
**Modo**, **Filtro** y **NR**. Con «–» el ajuste se queda como está. En USB-D,
LSB-D, CW-D, CW-R-D y RADE, StyXmtr regula el filtro y la NR por sí mismo y los
dos campos aparecen en gris. El botón **Borrar** quita una fila. **Valores iniciales**
recupera las cinco filas predefinidas y conserva las suyas. La tabla vale para todos los
layouts.

En **User-Btn** compone el área que hay detrás del botón **User-Btn**. El botón está en la fila de paneles 2, entre Tune y Voice-Keyer, y abre un área con columnas una al lado de otra. En **Número de columnas** fija cuántas hay, de una a cinco; de fábrica tres. Normalmente las columnas se reparten la anchura por igual. Si marca **Los controles mantienen su anchura estándar**, cada columna es tan ancha como la columna derecha, y con un receptor Memory tan ancha como la izquierda. Las columnas quedan entonces en el centro, con el mismo espacio libre a izquierda y derecha. Cada columna tiene tres posiciones, una debajo de otra. Para cada posición elige uno de los grupos que también pueden ir en la columna izquierda o derecha, por ejemplo VFO, Audio o Transmit, o un solo receptor Memory. Con **–** una posición queda vacía y los grupos de debajo suben. En una columna cada grupo está solo una vez: si elige uno que ya está allí, las dos posiciones se intercambian. En cambio, el mismo grupo puede aparecer en varias columnas y a la vez en una columna lateral; todos muestran lo mismo. Los receptores Memory no aparecen en la lista como grupo entero, sino uno a uno: **Receptor Memory MR1**, **MR2**, etc., tantos como indique **Número de receptores Memory** en Apariencia. Si allí pone 4, encontrará de MR1 a MR4. Un receptor muestra en el área User lo mismo que en su columna y se maneja igual. Una columna que oculte conserva su elección para más tarde. De fábrica están Recepción, Transmit y Audio una al lado de otra, un grupo por columna. Cada disposición guarda su propia elección y la casilla.

En **Botones del grupo GPO** pone nombres propios a los ocho botones GPO, por ejemplo «Antena 2 m». Si deja un campo vacío, el botón sigue llamándose GPO 1 a GPO 8. Los nombres valen para todos los layouts. Qué relé conmuta un botón se ajusta en **Control IO**.

En **StyXmtr-Reporter** decide si StyXmtr publica en internet su frecuencia de
recepción en QO-100 y si los indicativos de otras estaciones aparecen sobre la
cascada. De fábrica, ambas cosas están desactivadas. **Mostrar la lista** abre
la ventana con todas las estaciones (sección 9.10).

En **Interfaces** activa la salida rigctld, el servidor TCI y el uso compartido
con LogRunner, con dirección y clave para copiarlas. **MIDI** configura un controlador MIDI
(apartado 9.4); **Consola**, la Logitech MX Creative Console sin Logi
Options+ (apartado 9.5.1). **Registro** muestra el estado y el
campo para la clave.

**Acerca de** muestra la versión, las carpetas de datos y los componentes
incluidos. Aquí también busca una versión nueva y la descarga (apartado 2.4).

**Informe de errores** reúne todo lo que el autor necesita para encontrar un
fallo (capítulo 15).


## 11. Registro

StyXmtr es gratuito. Una **beta** funciona 90 días desde su compilación y no
necesita registro. 14 días antes del final lo recuerda, y después solo
arranca con el aviso de la nueva versión.

Una **versión completa** funciona 30 días sin registro. Después necesita una
clave. Se registra con su indicativo y su dirección de correo electrónico en
la web y recibe una clave que empieza por `PT1-`. Introdúzcala en la ventana
de inicio o en *Ajustes > Registro*. Lo más fácil es copiarla del correo y
pegarla en el campo con Ctrl+V o con el botón derecho del ratón (*Pegar*).
StyXmtr quita por sí mismo los espacios y saltos de línea del correo. La clave no caduca, y StyXmtr la
comprueba sin internet. Una clave de LogRunner (`LR1-`) no sirve aquí, StyXmtr
necesita la suya.

El registro no cuesta nada y no le obliga a nada. Solo lo usamos para saber
quién utiliza StyXmtr. Así lo dice también la parte superior de la página
*Registro*.

Debajo del botón *Registrar (web)* está la sección **Apoyo**. Si StyXmtr le
facilita la operación, un café virtual siempre se agradece. Los botones
*Invitar a un café (Ko-fi)* y *Apoyar por PayPal* abren la página en el
navegador, y debajo aparecen las dos direcciones en texto claro.


## 12. Herramientas

### 12.1 Calibrar desde la línea de comandos

`styxmtr-calibrate` hace la misma medición que *Calibrar la recepción*, por
ejemplo para la Pi junto a la parábola. Nunca transmite.

```
styxmtr-calibrate --config <archivo.json>
```

Sin `--apply` solo muestra los resultados. Con `--apply` escribe la ganancia y
el nivel de ruido en el archivo indicado. Cierre antes StyXmtr para que el
Pluto esté libre.

### 12.2 La StyXmtr-Bridge

`styxmtr-service --net` es la StyXmtr-Bridge para la Pi junto a la parábola,
como en el apartado 2.3. Habla el mismo protocolo de línea que el servicio de
LogRunner.


## 13. Línea de comandos

| Opción | Efecto |
|---|---|
| `--config <archivo>` | configuración propia en lugar de la de LogRunner |
| `--uri <uri>` | calcular directamente en este equipo |
| `--remote <host[:puerto]>` y `--token <t>` | conectarse a una StyXmtr-Bridge |
| `--no-tx` | bloquear la transmisión |
| `--rigctld`, `--rigctld-port <n>` | activar la salida rigctld |
| `--tci`, `--tci-port <n>` | activar el servidor TCI (puerto 50001 o el indicado) |
| `--share`, `--share-port <n>`, `--share-lan` | compartir con LogRunner; con `--share-lan` también en la red y no solo en el mismo PC |
| `--muted`, `--no-audio` | arrancar silenciado, o sin audio |
| `--version` | mostrar la versión |
| `--diagnose` | escribir el informe de errores en un archivo y abrirlo, sin interfaz (capítulo 15) |


## 14. Si algo no funciona

**«libiio nicht gefunden» (libiio no encontrado)**: En Windows y en el Mac,
libiio forma parte de StyXmtr. Si falta, la instalación está incompleta:
vuelva a instalar StyXmtr. En la Pi falta el paquete `libiio0`.

**El Pluto no se abre**: Compruebe la dirección en *Ajustes > Radio*. Si LogRunner o un servicio ya tiene el Pluto, está ocupado.

**En el Mac, StyXmtr no encuentra el Pluto**: Permita la red local en
*Ajustes del Sistema > Privacidad y seguridad* (apartado 2.2).

**«Transmisión bloqueada»**: Ha arrancado StyXmtr con `--no-tx`.

**CW, AM o FM no se pueden transmitir en QO-100**: Es intencionado, vea el
capítulo 7.
Con un programa de CW puede transmitir CW en CW-D o CW-R-D también en
QO-100 (apartado 9.6).

**No se puede elegir la unidad S, dBm o dBµV**: En QO-100 la baliza aún no
está enganchada. En una banda directa la frecuencia está por debajo de
144 MHz, donde no hay una referencia definida para S9.

**HamDRM no encuentra ninguna imagen**: Compruebe que está en USB y que NR y
Auto notch están desactivados. Si quedan huecos, ayuda REQ Missing (apartado
7.8).

**«Port … ist auf diesem PC belegt»** o **«Port … nicht frei»** (puerto
ocupado) en la salida rigctld, en el servidor TCI o al compartir: Otro programa ya usa el puerto,
por ejemplo un LogRunner en marcha.

**No hay sonido**: Compruebe en *Ajustes > Audio* qué altavoz está elegido y
si AF Mute está activado.

**La consola sigue «no encontrada»**: En la Pi quizá falta la regla de udev.
Ejecute de nuevo el script de instalación. El dialpad tiene que estar
emparejado en los ajustes Bluetooth del sistema y puesto en el canal de este
ordenador (tecla Easy-Switch). En Windows y macOS, si no, un aviso dice que
Logi Options+ está en marcha (apartado 9.5.1).

**El dialpad no se abre en el Mac**: Por Bluetooth el dialpad también se
presenta como ratón. macOS solo entrega esos dispositivos con el permiso
*Monitorización de entrada*. StyXmtr lo pide en el primer intento. Active
StyXmtr en *Ajustes del Sistema > Privacidad y seguridad > Monitorización de
entrada* y reinicie StyXmtr. Tras cada actualización macOS vuelve a
preguntar. El keypad con cable USB no necesita el permiso.

**El keypad muestra imágenes de Logi Options+**: Entonces Options+ sigue en
marcha y pinta encima de las imágenes de StyXmtr. Deténgalo con el botón de la
página *Consola*.

**Cortes en el audio o huecos en la señal transmitida**: La barra de estado
cuenta los bloques perdidos y los cortes. Si las cifras suben, conecte el
ordenador y el Pluto a la red por cable en lugar de wifi. Si la barra
inferior indica *El Pluto solo entrega …* o *Transmisión: el Pluto solo recibe
…*, la conexión no da abasto con la frecuencia de muestreo (capítulo 10,
frecuencia de muestreo).

También puede comprobar el camino hasta el Pluto sin StyXmtr. Tres cosas
delatan con más frecuencia un adaptador de red poco adecuado:

- **Velocidad del enlace.** Muchos adaptadores de red USB solo enlazan a
  100 Mbit/s. En el día a día no se nota. StyXmtr envía 4 bytes
  por muestra en cada sentido. A 0,768 MS/s son unos 3,1 MB/s (25 Mbit/s), a
  1,344 MS/s unos 5,4 MB/s (43 Mbit/s), a 2,304 MS/s unos 9,2 MB/s
  (74 Mbit/s) y a 3,072 MS/s unos 12,3 MB/s (98 Mbit/s). Eso va hacia el
  Pluto y otro tanto vuelve, más un poco para el protocolo de red. El
  cable lleva cada sentido por separado, así que los 100 Mbit/s valen para
  cada sentido. Sobre el papel alcanza hasta 2,304 MS/s, pero no para
  3,072 MS/s. En Windows, PowerShell muestra la velocidad de cada adaptador:

  ```
  Get-NetAdapter | Format-Table Name, InterfaceDescription, LinkSpeed
  ```

  En Linux y en la Pi, `ethtool eth0` (ajuste el nombre del adaptador)
  muestra la línea `Speed`; en el Mac, *Ajustes del Sistema > Red >
  Detalles > Hardware*.

- **Tiempo de respuesta irregular.** Un ping durante un minuto muestra si
  los paquetes llegan de forma regular. Ponga la dirección de su Pluto:

  ```
  ping -n 60 -l 1400 192.168.2.1
  ```

  En el Mac y en Linux es `ping -c 60 -s 1400 192.168.2.1`. Por cable los
  tiempos suelen quedar por debajo de 2 ms. Picos sueltos de más de 20 ms o
  paquetes perdidos encajan con cortes cada segundo. Con wifi esos picos son
  normales; por eso el Pluto va por cable.

- **Ahorro de energía en el adaptador.** En las propiedades del adaptador
  (Windows: *Administrador de dispositivos > Adaptadores de red >
  Propiedades > Opciones avanzadas*) desactive *Energy Efficient Ethernet* o
  *Green Ethernet*. En *Administración de energía*, quite la marca «Permitir
  que el equipo apague este dispositivo». En Windows también cuenta la
  suspensión selectiva de USB de las opciones de energía. Estas funciones
  duermen el adaptador en pausas cortas, y despertarlo cuesta justo los
  milisegundos que le faltan al flujo de transmisión.

Si nada de esto ayuda, elija una frecuencia de muestreo menor. Con
0,768 MS/s StyXmtr funciona incluso con una conexión lenta.


## 15. Enviar un informe de errores

Si nada del capítulo 14 ayuda, escriba un correo al autor. Para que encuentre
el fallo enseguida, StyXmtr prepara todo lo necesario como texto.

Abra *Ajustes > Informe de errores*. StyXmtr reúne el informe en pocos
segundos: sistema y gráficos, conexión y Pluto, audio, MIDI, interfaces, la
configuración, sus ajustes y las últimas 300 líneas del registro. *Copiar al
portapapeles* lo copia, y usted lo pega en el correo. Añada en unas frases
qué hizo y qué pasó después. Si prefiere adjuntar un archivo, *Guardar como
archivo* deja el informe como `StyXmtr-Diagnose.txt` en la carpeta `StyXmtr`
de su carpeta de usuario.

En *Sistema* el informe dice también en qué ordenador funciona StyXmtr:
procesador, núcleos de CPU e hilos, memoria y, en Windows, el plan de energía. Añade
cuánto del ordenador usó StyXmtr: en el último minuto, como valor más alto en
5 segundos de los últimos 10 minutos, y desde el inicio. Los porcentajes
cuentan como en el Administrador de tareas, sobre todo el ordenador. Al lado
figura la carga de todos los programas juntos. Si el audio se corta o StyXmtr
avisa de que el Pluto entrega poco, esto muestra si el ordenador no da abasto.
El pico sigue ahí aunque ya esté recibiendo de nuevo tras transmitir.

Las claves, los tokens y las contraseñas no aparecen en el informe. Su
indicativo y la dirección del Pluto sí, porque sin ellos un fallo de conexión
es difícil de seguir. Usted ve el texto completo antes de enviarlo.

**Si StyXmtr no arranca**, no llega a los ajustes. Para eso hay un segundo
camino:

- Windows: *StyXmtr Informe de errores* en el menú Inicio
- Raspberry Pi: *StyXmtr Fehlerbericht* en el menú, bajo Hamradio
- Mac: en el Terminal, `/Applications/StyXmtr.app/Contents/MacOS/StyXmtr --diagnose`

Así se escribe el mismo informe, sin interfaz, en el archivo
`StyXmtr-Diagnose.txt`, que se abre en el editor de texto. StyXmtr también
mira qué hay conectado por USB y consulta la última dirección del Pluto que
usó.

StyXmtr escribe además su registro en el archivo `StyXmtr.log`, en la misma
carpeta. Cuando pasa de 1 MB, se aparta como `StyXmtr.log.1`.

## 16. Anexo: el procedimiento QTOC

QTOC está documentado abiertamente. Con los datos de este capítulo puede
construir su propio emisor y receptor QTOC que funcione junto con StyXmtr. Los
valores salen del código fuente (`src/dsp/pskcal.cpp`). Un test vuelve a
calcular los valores de prueba del final en cada compilación.

QTOC es libre. Cualquiera puede reproducirlo sin pedir permiso, también en sus
propios programas. El código fuente de StyXmtr está publicado en
github.com/DL1EGL/StyXmtr. Además de `src/dsp/pskcal.cpp` encontrará allí un
pequeño programa de referencia en Python, `tools/qtoc_reference.py` (apartado
16.8).

### 16.1 Resumen

| Magnitud | Valor |
|---|---|
| Modulación | BPSK, espectro ensanchado por secuencia directa, una pasada del código por símbolo |
| Velocidad de chip | 1000 chips/s (duración de chip Tc = 1 ms) |
| Código de ensanchado | secuencia m, 31 chips |
| Duración de símbolo (periodo) | 31 ms, unos 32,26 símbolos/s |
| Forma de pulso | raíz de coseno alzado, roll-off 0,5, ±4 chips |
| Subportadora | 1500 Hz en la señal de audio |
| Ancho de banda ocupado | 1500 Hz, de 750 a 2250 Hz por encima de la frecuencia de emisión (USB) |
| Trama | 141 periodos = 4371 chips, con subida y bajada del filtro 4379 chips = 4,379 s |
| Una pasada | una trama; después el emisor sigue activado 1 s sin señal |

StyXmtr emite la señal de audio en USB-D, es decir sin ecualizador ni
compresor, en la frecuencia ajustada dentro de la parte SSB de QO-100 o en el tramo
para modos digitales (subida de 2400,080 a 2400,150 MHz, hasta 2700 Hz de ancho
de banda). En LSB-D queda en espejo por debajo. Un receptor no necesita saber
nada del nivel ni de la fase de la portadora; el procedimiento está pensado para
ello.

### 16.2 El código de ensanchado

El código es la secuencia m del polinomio x⁵ + x³ + 1, generada con un registro
de desplazamiento de 5 bits que arranca con todo unos. Cada paso entrega el bit
más bajo. Un 1 se convierte en el chip −1, un 0 en el chip +1:

```
state = 0b11111                       # 5 bits
for i in 0..30:
    bit     = state & 1
    chip[i] = -1 if bit else +1
    fb      = (state ^ (state >> 3)) & 1
    state   = (state >> 1) | (fb << 4)
```

Resulta (+ para +1, − para −1) `-----++--+-++-++++-+-+---+--+++`. La
autocorrelación cíclica vale 31 con desplazamiento 0 y −1 en todos los demás.
Cada periodo de la trama empieza por el chip 0.

### 16.3 La trama

Cada periodo k lleva un signo s[k], +1 o −1. Los 31 chips del periodo se
multiplican por él. La trama tiene tres partes:

| Periodos | Parte | Signo |
|---|---|---|
| 0 a 47 | preámbulo | todos +1 |
| 48 a 60 | sincronismo | s[k] = s[k−1] · d, con d del Barker 13 negado: − − − − − + + − − + − + − |
| 61 a 140 | carga útil, 80 bits | s[k] = s[k−1] · (bit 1 da −1, bit 0 da +1) |

El sincronismo y la carga útil van, por tanto, en codificación diferencial: un
1 invierte el signo, un 0 lo mantiene. Así una fase de portadora desconocida no
molesta. El preámbulo termina en +1, por eso los periodos de sincronismo 48 a
60 llevan `-+-+---+--++-`. El primer bit de la carga útil se refiere al último
periodo de sincronismo (−1).

### 16.4 La carga útil

Los 80 bits salen con el bit más significativo primero:

| Bits | Contenido |
|---|---|
| 0 a 59 | indicativo, 10 caracteres de 6 bits |
| 60 a 63 | número de pasada 0 a 15 |
| 64 a 79 | CRC-16/CCITT-FALSE sobre los bits 0 a 63 |

El alfabeto: 0 es el espacio y rellena los indicativos cortos, 1 a 26 son A a Z,
27 a 36 las cifras 0 a 9, 37 es «/» y 38 es «-». Los valores 39 a 63 no
aparecen; en ese caso el receptor descarta la trama. Antes de emitir, el
indicativo pasa a mayúsculas, se eliminan los demás caracteres y se corta a los
10 caracteres. Al leer se quitan los espacios del final.

El número de pasada distingue pasadas sucesivas de la misma estación. StyXmtr lo
incrementa en cada pasada; después de 15 viene 0.

Para la suma de comprobación, los bits 0 a 63 se empaquetan en 8 bytes, con el
bit más significativo primero. CRC-16/CCITT-FALSE significa: polinomio 0x1021,
valor inicial 0xFFFF, sin reflexión de bits y sin XOR final. Los 16 bits siguen
también con el más significativo primero.

Un ejemplo: «DL1EGL» da los valores de carácter 4, 12, 28, 5, 7, 12 y cuatro
veces 0 como relleno. Con el número de pasada 3 y la suma de control, son los 80
bits de 16.7.

### 16.5 La forma de onda

Cada chip se conforma con un pulso de raíz de coseno alzado (roll-off 0,5),
recortado a ±4 chips y llevado a un pico de 1. El chip 0 del primer periodo está
4 chips después de la primera muestra. La señal en banda base x(t) se multiplica
por un coseno de 1500 Hz cuya fase es 0 en la primera muestra:

```
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(t) otherwise  = (sin(pi t (1-b)) + 4 b t cos(pi t (1+b))) / (pi t (1 - (4 b t)^2))
p(t)            = h(t) / h(0)  for |t| <= 4,  else 0        (t in chips, b = 0.5)

x(t)  = sum over i = 0..4370 of  s[i div 31] * chip[i mod 31] * p(t/Tc - 4 - i)
a(t)  = x(t) * cos(2 pi * 1500 Hz * t)                     (Tc = 1 ms, t = 0 at sample 0)
```

Al final StyXmtr lleva el resultado a un pico de 1. La frecuencia de muestreo es
libre. Tune-PWR fija el nivel de emisión.

### 16.6 Recibir

Cómo funcione un receptor queda a su elección. Así lo hace StyXmtr, y es fácil
de reproducir:

1. Mezclar la recepción (en QO-100, tras la corrección por baliza) desde la
   frecuencia de emisión más 1500 Hz a 0 Hz y diezmar a unos 4 kHz. Un
   periodo tiene entonces 124 muestras.
2. Búsqueda gruesa: correlar bloques de 31 ms de forma cíclica con el código
   (mediante la FFT), para hipótesis de frecuencia separadas 16 Hz. Las
   magnitudes sumadas sobre 48 bloques dan la fase del código y la frecuencia.
3. Desensanchar periodo a periodo en esa fase del código. Se obtiene un valor
   complejo z[k] por periodo.
4. Decidir de forma diferencial: Re(z[k] · conj(z[k−1])) < 0 significa bit 1.
   Preámbulo y palabra de sincronismo fijan el inicio de la trama.
5. Frecuencia fina: el preámbulo desensanchado es una portadora pura. Su giro
   de un periodo a otro da la frecuencia con fracciones de hercio.
6. Leer los 80 bits de carga útil y comprobar la suma de comprobación.

QTOC busca su propio eco con un margen de ±5 kHz, QTOC-Decode las tramas ajenas
con ±3 kHz. Como la señal está ensanchada, en la cascada queda unos 17 dB por
debajo de una portadora de la misma potencia. La correlación sobre toda la trama
recupera esa energía.

Los pasos 4 y 5 también pueden intercambiarse. El cuadrado de z[k] ·
conj(z[k−1]) ya no depende de los datos y da el giro antes de decidir. Así lo
hace el programa de referencia. Importa porque un resto de 8 Hz ya gira la fase
90° de un periodo al siguiente.

En lugar de datos I/Q sirve también el audio de un receptor SSB corriente en
USB. La trama queda entonces en 1500 Hz dentro de la banda de audio, y el paso 1
lleva esos 1500 Hz a 0 Hz. Para la frecuencia de emisión de la otra estación,
reste 1500 Hz al centro de la señal; en LSB, sume 1500 Hz. Así coloca
QTOC-Decode su marca en el VFO de la otra estación.

### 16.7 Valores de prueba

Con estos valores puede comprobar su propio codificador:

```
code (31 chips)                -----++--+-++-++++-+-+---+--+++
sync, period signs 48..60      -+-+---+--++-
CRC-16/CCITT-FALSE("123456789") 0x29B1
payload "DL1EGL", run 3        10C7051CC00000032C6C
  as bytes                     10 C7 05 1C C0 00 00 03 | CRC 2C 6C
audio "DL1EGL", run 3, 8000 Hz 35032 samples, sum of squares 8505.0258
  samples 4000..4005           -0.778686 -0.327081 0.617219 0.787136 0.000000 -0.696550
```

Las muestras son las del audio tras normalizarlo a un pico de 1 (apartado 16.5).
Con ellas comprueba de una vez la forma del impulso, la posición en el tiempo y
la subportadora.

### 16.8 El programa de referencia

`tools/qtoc_reference.py` es un pequeño codificador y decodificador en Python
que solo necesita numpy. Lo escribimos únicamente a partir de este capítulo, sin
ninguna parte de StyXmtr. Genera muestra a muestra la misma señal que StyXmtr, y
un test lo comprueba en cada compilación.

```
python qtoc_reference.py encode DL1EGL 3 qtoc.wav --rate 48000
python qtoc_reference.py decode grabacion.wav
python qtoc_reference.py selftest
```

`encode` escribe una trama como archivo WAV. Inyectada en un emisor SSB en USB,
es una trama QTOC en la frecuencia ajustada. Emita solo en los rangos de 16.1.

`decode` lee el audio de un receptor SSB en USB: un archivo WAV mono con
cualquier frecuencia de muestreo, de al menos 4,6 s y con la trama completa
dentro. Muestra indicativo, número de pasada, el inicio de la trama y la
desviación de la subportadora respecto a 1500 Hz. Busca ±600 Hz (`--search` lo
cambia) y lee tramas a partir de unos 25 dB-Hz de C/N0.

`selftest` comprueba los valores de 16.7 y lee una trama con ruido.

## 17. Anexo: el ALT-Modem

El ALT-Modem (Adaptive LDPC Transfer, apartado 7.9) está documentado abiertamente.
Con los datos de este capítulo puede construir su propio emisor y receptor que
funcione junto con StyXmtr. Los valores salen del código fuente
(`src/dsp/datalink*.cpp`, para el formato de imagen `src/app/strip_picture.cpp`,
para la respuesta automática `src/app/file_modem.cpp`). Un test vuelve a calcular
los valores de prueba de 17.9 en cada compilación.

El procedimiento es libre. Cualquiera puede reproducirlo sin pedir permiso, también en
sus propios programas. Nada va cifrado, y cada bloque lleva el indicativo de quien
emite. El código fuente de StyXmtr está publicado en github.com/DL1EGL/StyXmtr. Allí
encontrará también un pequeño programa de referencia en Python,
`tools/alt_modem_reference.py` (apartado 17.10).

### 17.1 Resumen

| Magnitud | Valor |
|---|---|
| Modulación | una portadora, BPSK, QPSK, 8PSK o 16APSK |
| Velocidad de símbolo | 2100 símbolos/s |
| Forma de pulso | raíz de coseno alzado, roll-off 0,2, ±12 símbolos |
| Centro en la señal de audio | 1550 Hz |
| Ancho de banda ocupado | 2520 Hz, de 290 a 2810 Hz por encima de la frecuencia de emisión (USB) |
| Protección contra errores | LDPC con tasa 1/2, 2/3 o 3/4, palabra de código de 16200 o 3240 bits |
| Transmisión | una serie de bloques sin pausa, de 0,50 a 8,65 s por bloque |

StyXmtr emite la señal de audio en USB-D, es decir sin ecualizador ni compresor. En
LSB-D queda en espejo, y entonces la otra estación también tiene que poner LSB. Un
receptor no necesita saber nada de la amplitud, del nivel elegido ni de la fase de la
portadora: todo está en la señal.

Así nace una transmisión: el nombre del archivo y el archivo forman una serie de
bytes, la **transferencia** (17.2). El emisor la corta en trozos y mete cada uno en un
bloque (17.3). Los bits del bloque se aleatorizan, reciben protección contra errores y
se reordenan (17.4, 17.5). De ahí salen los símbolos, a los que se añaden símbolos
conocidos para el receptor (17.6), y al final queda la señal de audio (17.7).

En todo este capítulo, los números de varios bytes empiezan por el byte más alto, y
los bytes por el bit más significativo. CRC-32 es la suma de comprobación que usan
también ZIP y PNG (polinomio 0x04C11DB7, reflejado, valor inicial y XOR final
0xFFFFFFFF).

En varios sitios hacen falta números aleatorios fijos. Salen de un pequeño generador
(xorshift32) que empieza con una semilla (seed) distinta para cada uso:

```
next():                                  # 32-bit unsigned, state = seed at first
    state ^= state << 13
    state ^= state >> 17
    state ^= state << 5
    return state
```

### 17.2 La transferencia

| Bytes | Contenido |
|---|---|
| 1 | longitud L del nombre del archivo, de 0 a 80 |
| L | nombre del archivo en ASCII imprimible (0x20 a 0x7E). StyXmtr sustituye los demás caracteres por «_» y acorta los nombres demasiado largos antes de la extensión |
| resto | el archivo, sin cambios |

La transferencia tiene un **identificador**: el CRC-32 de todos sus bytes. El mismo
archivo con el mismo nombre tiene, pues, siempre el mismo identificador. Todas las
posiciones de este capítulo cuentan desde el byte de longitud, que tiene la posición
0.

StyXmtr acepta archivos de hasta 4 MiB (4194304 bytes) y rechaza los vacíos. Conserva
imágenes (JPEG, JPEG 2000, PNG, GIF, BMP, AVIF y el formato de 17.11) y las extensiones
`.txt`, `.adi`, `.csv`, `.gpx` y `.pdf`. Todo lo demás lo descarta. Las imágenes propias
suele reducirlas y emitirlas en el formato de 17.11. Un archivo JPEG o JPEG 2000 que ya
es más pequeño sale sin cambios.

Un **mensaje** es un archivo normal con la extensión `.txt`. StyXmtr transmite como
máximo 200 caracteres y muestra como mensaje los archivos de texto de hasta 1000
bytes. El texto va en UTF-8 o Windows-1252: lo que no es UTF-8 válido, StyXmtr lo
lee como Windows-1252. El nombre es libre. StyXmtr usa la fecha y la hora en UTC y
un guion, por ejemplo `261227143000-.txt`.

### 17.3 El bloque

Cada bloque vale por sí solo. Dice a qué transferencia pertenece y en qué lugar van
sus bytes. Por eso los bloques pueden llegar en cualquier orden, llegar dos veces o
repetirse más tarde con otro nivel.

La carga útil de un bloque:

| Bytes | Contenido |
|---|---|
| 1 | formato: 0x10 para un trozo, 0x11 para un bloque de reserva (véase abajo). Descarte otros valores |
| 4 | identificador de la transferencia |
| 3 | longitud de toda la transferencia en bytes |
| 3 | posición de este trozo |
| 2 | longitud de este trozo, al menos 1 |
| 9 | indicativo, 12 caracteres de 6 bits cada uno |
| … | el trozo, y detrás bytes cero hasta el tamaño fijo |
| 4 | CRC-32 de todo lo anterior, incluidos los bytes cero |

En el indicativo, 0 significa «ningún carácter», lo termina y rellena el resto. De 1 a
26 son A a Z, de 27 a 36 las cifras 0 a 9, y 37 es «/». De 38 a 63 no aparecen,
StyXmtr los pasa por alto. «DL1EGL» da 4, 12, 28, 5, 7, 12 y seis veces 0.

Cuánto cabe depende del nivel y de la longitud del bloque. n son los bits de la
palabra de código, k los bits de datos que contiene. **Trozo** es la longitud máxima
del trozo, es decir, la carga útil menos 26:

| Número de modo | Modo | n | k | Carga útil, bytes | Trozo, bytes | Símbolos | Duración |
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

La carga útil se convierte en bits y ocupa los primeros de los k bits de datos. Los
bits que sobran al final, porque k no es múltiplo de 8, son 0.

Qué bloques elige queda a su criterio. StyXmtr emite bloques largos en el nivel
elegido. El resto sale en bloques cortos, un modo más arriba en la tabla (tras QPSK
3/4, pues, QPSK 1/2; BPSK 1/2 se queda igual), siempre que juntos tengan menos
símbolos que un bloque largo.

Los **bloques de reserva** son opcionales. Cada uno sustituye a cualquier bloque perdido.
Imagine una suma de control con la que se puede recalcular un trozo que falta: con dos
bloques de reserva son dos trozos, sean cuales sean. Un emisor puede omitirlos, y un
receptor sencillo puede pasarlos por alto. Se construyen como arriba, con estas
diferencias: el formato es 0x11. En lugar de la posición figura el número r del bloque de
reserva, desde 0. La longitud es S, y en vez del trozo siguen S bytes calculados a partir
de toda la transferencia (código de Cauchy):

```
K = ceil(total / S),   piece i = bytes i*S .. i*S + S-1 of the transfer, then zeros
spare block r = 0, 1, ...:
    byte j = sum over i = 0 .. K-1 of  (piece i)[j] * inverse((255 - r) XOR i)
GF(256), polynomial 0x11D:  a + b = a XOR b,   2 * a = a << 1, XOR 0x11D if above 255
K + number of spare blocks <= 256
```

S es libre mientras quepa en el bloque. StyXmtr toma el trozo más grande del nivel según la
tabla y añade los bloques de reserva al final como bloques largos del mismo nivel. Con el
10 o el 20 % emite esa proporción de K, redondeada. A partir de K = 256, y al reenviar
partes, no emite ninguno.

### 17.4 Aleatorizar y proteger contra errores

Primero se **aleatorizan** los k bits de datos: a cada bit se le aplica un XOR con el
bit más alto del siguiente número aleatorio, semilla 5, empezando de nuevo en cada
bloque. También se aleatorizan los bits cero que sobran al final.

Después viene el **código LDPC**. Añade m = n − k bits de paridad a los k bits de
datos. Los bits de datos están divididos en grupos de Z bits. Para cada grupo, la
tabla de 17.5 da una serie de números t:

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

Para el receptor esto significa: la comprobación i abarca todos los bits de datos que
actúan sobre sum[i], además de parity[i] y, salvo para i = 0, parity[i−1]. Juntos dan
siempre 0.

Por último se **reordenan** los n bits, para que una perturbación breve afecte solo un
poco a muchos lugares de la palabra de código:

```
place = [0, 1, ..., n-1],   seed 4
for i = n-1 down to 1:
    j = next() mod (i + 1)
    swap place[i], place[j]
sent[place[i]] = codeword[i]                          # i = 0 .. n-1
```

### 17.5 Las tablas de los seis códigos

Cada grupo es una serie de números. Los primeros grupos ocupan una línea cada uno;
después siguen grupos de tres números, separados por «|». Entre paréntesis figura
cuántos grupos tienen qué longitud. Los grupos se cuentan de izquierda a derecha y de
arriba abajo.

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

### 17.6 Los símbolos de un bloque

| Símbolos | Parte |
|---|---|
| 96 | preámbulo: símbolos QPSK conocidos, semilla 4024 |
| 64 | número de modo, BPSK |
| después 90 y 10 alternándose | 90 símbolos de datos, 10 pilotos, hasta emitir los n bits |

Cada bloque termina con 10 pilotos. El siguiente va inmediatamente detrás, sin pausa.

**Asignación de los bits.** Cada símbolo toma 1, 2, 3 o 4 bits de `sent`; el primero
es el más significativo. Los ángulos van en grados y el módulo es 1, salvo en 16APSK:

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

**El preámbulo y los pilotos** son símbolos QPSK. Su valor de 0 a 3 son los dos bits
más altos del siguiente número aleatorio. Los pilotos tienen la semilla 3 y siguen
contando a lo largo de todo el bloque: los primeros 10 valores para el primer grupo,
los 10 siguientes para el segundo. Cada bloque vuelve a empezar desde el principio.

**El número de modo** m figura en la tabla de 17.3. Se emite como una de doce
secuencias de Walsh. Son secuencias de 64 signos que, de dos en dos, se diferencian
exactamente en la mitad de los lugares, y por eso se distinguen incluso con señal
débil:

```
for i = 0 .. 63:                                      # seed 2, m = mode number
    r      = next() >> 31
    w      = (number of ones in (m AND i)) mod 2
    out[i] = -1 if r != w else +1
```

### 17.7 La forma de la señal

Los símbolos de todos los bloques forman una sola serie de N símbolos. A cada uno se
le da la forma de un pulso de raíz de coseno alzado, y el conjunto se desplaza a 1550
Hz:

```
T = 1 / 2100 s,   b = 0.2
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(u) otherwise  = (sin(pi u (1-b)) + 4 b u cos(pi u (1+b))) / (pi u (1 - (4 b u)^2))
h(u)            = 0  for u < -12 and for u >= 12      (u in symbols)

x(t) = sum over i = 0 .. N-1 of  symbol[i] * h(t/T - 12 - i)
a(t) = Re( x(t) * exp(j 2 pi * 1550 Hz * t) ) / max |x|       (t = 0 at sample 0)
```

La serie dura (N + 24) / 2100 segundos, redondeados hacia abajo a muestras enteras.
Antes, StyXmtr emite 0,4 s de silencio para que el emisor esté activado con seguridad,
y después 0,2 s. La frecuencia de muestreo es libre; StyXmtr usa 16000 Hz. «max |x|»
es el pico más alto de la envolvente, medido en estas muestras. StyXmtr modula hasta
0,891 de ese pico (−1 dBFS). No recorte la señal: cuesta margen, sobre todo en 16APSK.

### 17.8 Recibir

Cómo funcione un receptor queda a su elección. Así lo hace StyXmtr, y es fácil de
reproducir:

1. Mezclar el audio de 1550 Hz a 0 Hz y filtrarlo con el mismo pulso de raíz de coseno
   alzado. Bastan cuatro muestras por símbolo.
2. Buscar el preámbulo: comparar en cada lugar con los 96 símbolos conocidos. Para que
   una desviación de frecuencia no estorbe, StyXmtr suma los símbolos de 8 en 8 y
   prueba después desviaciones de hasta ±64 Hz en pasos de 8 Hz. Cuenta la parte de la
   energía que encaja con el preámbulo. Para que tampoco estorbe una desviación mayor,
   busca en cinco bandas contiguas, desplazadas 0, ±128 y ±256 Hz. Cada una necesita su
   propio filtro, pues con demasiada desviación el filtro recorta la señal.
3. Leer el número de modo: probar las doce secuencias. Junto con el preámbulo dan
   también la desviación con una precisión de 1 Hz. Ahora se conoce la longitud del
   bloque.
4. Cuando el bloque ha llegado entero, determinar con el preámbulo, el número de modo
   y los pilotos el reloj, la frecuencia exacta y su deriva. El reloj importa: si las
   tarjetas de sonido difieren en 50 ppm, al final del bloque más largo son ya 0,9
   símbolos. StyXmtr compensa hasta 60 ppm.
5. Estimar de forma continua la fase de la portadora con los símbolos conocidos y
   deshacer su giro.
6. Calcular de cada símbolo de datos una probabilidad para cada bit, deshacer la
   reordenación y decodificar el código LDPC de forma iterativa (belief propagation).
7. Si no sale, ayudan los bits provisionales: con ellos se estima mejor la fase y se
   decodifica otra vez. StyXmtr lo hace hasta cuatro veces.
8. Deshacer la aleatorización, comprobar CRC-32 y formato, y escribir el trozo en su
   posición.
9. Si hay al menos tantos bloques de reserva con el mismo S como trozos (de S bytes cada
   uno) a los que les falta algo, estos se pueden calcular: quitar de cada bloque de
   reserva los trozos conocidos y resolver después el sistema de ecuaciones lineales en
   GF(256). Siempre tiene exactamente una solución.

Cuando están todos los bytes de una transferencia, su CRC-32 tiene que dar el
identificador. Si no, descártela. Varias transferencias pueden alternarse; StyXmtr
guarda las ocho últimas. No se fíe de ningún número del bloque antes de comprobarlo:
la longitud del trozo tiene que caber en el bloque, la posición más la longitud en la
transferencia (en un bloque de reserva: K + r como máximo 255), y esta no puede superar 4 MiB más el nombre. También el nombre del
archivo puede ser peligroso, por ejemplo si lleva una ruta.

Para StyXmtr, las dos estaciones juntas pueden estar como mucho a unos 320 Hz de la
frecuencia, y esta puede moverse hasta 1,5 Hz por segundo. La tabla siguiente da la
S/N necesaria en 3 kHz de ancho de banda. Con ella llegaron en la simulación 1500 de
1500 bloques, con ruido blanco, hasta ±30 Hz de desviación, ±0,5 Hz/s de deriva y ±20
ppm de error de reloj:

| BPSK 1/2 | QPSK 1/2 | QPSK 3/4 | 8PSK 2/3 | 16APSK 2/3 | 16APSK 3/4 |
|---|---|---|---|---|---|
| −2,8 dB | 0,3 dB | 3,4 dB | 6,0 dB | 8,3 dB | 10,0 dB |

**Pedir lo que falta.** Una petición es una transferencia normal con el nombre de
archivo `req.alt`. El indicativo del bloque dice quién pide. El archivo contiene:

| Bytes | Contenido |
|---|---|
| 1 | formato, siempre 0x01 |
| 4 | identificador de la transferencia de que se trata |
| 3 | su longitud en bytes |
| 3 + 3 por cada uno | posición y longitud de cada tramo que falta |

Son de 1 a 100 tramos, en orden ascendente y con separación entre ellos. Si hay más
huecos, el último tramo llega hasta el final del último hueco. StyXmtr emite las
peticiones con QPSK 1/2, o con BPSK 1/2 si la imagen llegó así. Para los bloques vale
la regla de 17.3, así que las peticiones cortas salen como bloque corto en BPSK 1/2.
Quien emitió el archivo envía esos bytes en bloques nuevos con el mismo identificador,
en cualquier nivel. StyXmtr usa un nivel más robusto que antes.

**Pedir y reenviar automáticamente.** Ambas cosas son opcionales. En StyXmtr las
activa el operador con **REQ Auto** y **REQ Ack Auto**. Si su programa también lo
hace, lo mejor es respetar los mismos tiempos, para que las estaciones no transmitan
unas encima de otras:

* **Pedir:** Tras el final de la transmisión, esperar 4 s más un tiempo aleatorio de
  hasta 3 s. Si entretanto empieza una transmisión, volver a esperar después de
  ella. Por transferencia salen como máximo dos peticiones. Si la primera no trajo
  nada nuevo, la segunda sale como pronto 15 s después del final de la primera,
  más la misma espera que antes de ella. Los 15 s vuelven a contar tras cada señal de otra
  estación. Si faltan partes de varias transferencias, StyXmtr las pide por turno, cada
  una con su propia petición y con las mismas esperas entre ellas.
* **Reenviar:** Esperar hasta que durante 9 s no se haya oído ninguna señal del
  ALT-Modem. Es más que la espera antes de pedir. Así pueden preguntar todas las
  estaciones, y un solo reenvío con todos los tramos pedidos sirve para todas.
  StyXmtr reenvía automáticamente como máximo tres veces por transferencia.
* **Solo la estación aludida:** StyXmtr conserva sus últimas ocho transferencias. Si
  no conoce el identificador o un tramo queda fuera del archivo, calla. Si falta
  algo de una petición, nadie lo vuelve a pedir.
* **La misma frecuencia:** StyXmtr solo responde si la frecuencia ajustada está como
  máximo a 100 Hz de aquella en la que se hizo la transferencia.

A través de un satélite se oye uno a sí mismo. Por eso StyXmtr ignora todo lo que
llega durante su propia transmisión y hasta 1 s después. Solo en la autoprueba trata
su propia transmisión como la de otra estación. También para su programa es una
buena manera de comprobar la petición y el reenvío sin una segunda estación.

### 17.9 Valores de prueba

Con estos valores puede comprobar su propio emisor paso a paso:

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

Las muestras valen para la serie sola, sin el silencio de antes y después, calculadas
con max |x| = 1 (17.7). Con ellas comprueba de una vez la forma del pulso, la posición
en el tiempo y la portadora.

### 17.10 El programa de referencia

`tools/alt_modem_reference.py` es un pequeño codificador y decodificador en Python que
solo necesita numpy. Está escrito únicamente a partir de este capítulo, sin ninguna
parte de StyXmtr. Lo hemos comprobado con StyXmtr en ambos sentidos.

```
python alt_modem_reference.py encode foto.jp2 DL1EGL 1 alt.wav --rate 48000
python alt_modem_reference.py encode foto.jp2 DL1EGL 1 alt.wav --reserve 10
python alt_modem_reference.py decode grabacion.wav --out carpeta
python alt_modem_reference.py request grabacion.wav DL2XYZ request.wav
python alt_modem_reference.py encode foto.jp2 DL1EGL 0 again.wav --parts 1404..4211,20500..20999
python alt_modem_reference.py pack foto.jpg foto.sxp --quality 50
python alt_modem_reference.py unpack foto.sxp foto.png
python alt_modem_reference.py selftest
```

`encode` escribe una transmisión como archivo WAV: archivo, indicativo, nivel de 0
(BPSK 1/2) a 5 (16APSK 3/4). Inyectada en un emisor SSB en USB, es una transmisión del
ALT-Modem en la frecuencia ajustada. Sin `--rate` son 48000 muestras por segundo.
`--reserve` añade bloques de reserva, en tanto por ciento de los bloques largos.

`decode` lee el audio de un receptor SSB en USB de un archivo WAV mono. Muestra cada
bloque con nivel, indicativo y posición, y con `--out` guarda los archivos completos.
Está pensado para grabaciones, no para recepción en directo. Hemos leído con ambos
cuatro grabaciones hechas por QO-100: con QPSK y 8PSK salieron los mismos archivos;
con 16APSK muy justo, StyXmtr leyó un bloque más en dos de ellas.

`request` busca en una grabación la última transferencia incompleta y escribe la
petición correspondiente, con el indicativo de la estación que pide. `encode` con
`--parts` es la respuesta: transmite de nuevo solo esos bytes de la transferencia.
Las posiciones figuran en la salida de `decode`. El archivo y su nombre deben ser
los mismos que la primera vez; si no, cambia el identificador. El programa no
responde automáticamente.

`selftest` comprueba los valores de 17.9 y lee una transmisión con ruido en cada
nivel y otra a la que le faltan dos bloques.

`pack` y `unpack` convierten imágenes al formato de 17.11 y de vuelta. `unpack` acepta
también un archivo que termina a la mitad y muestra lo que se ve hasta ahí. Solo estos
dos necesitan además Pillow 11.3 o posterior, porque incluye un códec AV1.

### 17.11 El formato de imagen

Para el ALT-Modem una imagen es un archivo como cualquier otro, así que también puede
emitir JPEG o PNG. Para las imágenes propias, StyXmtr usa un formato que ya muestra algo
durante la transferencia: una pequeña **vista previa** de toda la imagen y después la
imagen nítida en **franjas** horizontales. Cada parte se puede leer por sí sola. Por eso
un hueco solo cuesta la franja en la que está.

El nombre del archivo termina en `.sxp`, pero el formato se reconoce por los cuatro
primeros bytes:

| Bytes | Contenido |
|---|---|
| 4 | Marca «SXP1» (53 58 50 31) |
| 2 | Anchura W en píxeles |
| 2 | Altura H en píxeles |
| 2 | Altura S de una franja, par y al menos 16 |
| 3 | Longitud de la vista previa en bytes |
| 3 cada una | Longitud de cada franja en bytes, de arriba abajo |
| … | la vista previa |
| … | las franjas, de arriba abajo |

Hay H / S franjas, redondeando hacia arriba. Todas tienen W píxeles de ancho y S de
alto; la última, la altura que quede. La vista previa tiene un cuarto de la anchura y de
la altura, también redondeando hacia arriba. Una imagen puede tener como máximo 8192
píxeles por lado y 16 millones de píxeles en total.

La vista previa y las franjas son cada una una sola imagen fija en **AV1**, como las que
contienen los archivos AVIF:

* 8 bits por color, resolución de color 4:2:0. Cada valor de color está en el centro de
  sus cuatro píxeles.
* Colores sRGB, convertidos con la matriz de BT.601, rango completo de 0 a 255. Esto
  vale siempre, diga lo que diga la cabecera AV1.
* Cada OBU, es decir, cada sección del flujo de datos AV1, indica su longitud. StyXmtr
  omite el Temporal Delimiter del principio (12 00), porque aquí no dice nada.

Cuánto comprime es decisión suya. El receptor no necesita ninguno de los valores
siguientes. Solo ayudan si sus imágenes deben ocupar más o menos lo mismo que las de
StyXmtr:

* Franjas de 64 píxeles de alto. Con 128 píxeles se ahorra alrededor del 4 % de los
  datos, pero la imagen se vuelve nítida en pasos más gruesos. Con 32 píxeles hace
  falta entre un 16 y un 19 % más.
* Codificador libaom con `tune=iq`, `cpu-used` 6 y cuantizador fijo de 0 a 63: 60
  para *Low*, 52 para *Normal*, 44 para *High* y 46 para la vista previa.
* Como máximo 0,3, 0,6 o 1 bit por píxel para todo el archivo. Si es mayor, StyXmtr
  sube el cuantizador de las franjas en pasos de 3 hasta que quepa o se llegue a 63.

Así muestra la imagen un receptor: en cuanto están la cabecera y las longitudes, sabe
dónde está cada parte. Cuando la vista previa está completa, la amplía a toda la imagen.
Cada franja completa se coloca encima en su lugar. Compruebe también aquí cada número
antes de reservar memoria, y descarte las partes cuyo tamaño no coincida con la
cabecera.

Para comprobarlo, una imagen de 32 × 32 píxeles en dos franjas, de 140 bytes:

```
5358503100200020001000002D0000260000260A081808BF6880868342322117878786218492
493E454000903EB0D3FD8AFADE26CCE04E70A5B3EB6594A61A120A091810FFED1010D0684032
1917878786218492493E400000AEBC3B178082A6FBBDED131ED00A091810FFED1010D0684032
1917878786218492493E400000AEBC3B177CB5818CC9051594D0
```

La vista previa empieza en el byte 19, las franjas en 64 y 102. La mitad superior tiene
el color RGB 200, 40, 40, la inferior 30, 60, 190. Su resultado puede diferir en 1,
según el redondeo.
