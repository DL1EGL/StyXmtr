# StyXmtr – Manual

*Versão 0.8.4b32 (beta), 2 de janeiro de 2027*

---

## 1. O que é

O **StyXmtr** transforma um ADALM-Pluto ou um Pluto Plus num transceptor.
Recebe e emite através do satélite QO-100 e diretamente em 2 m, 70 cm, 23 cm
e 13 cm. Na medida em que o seu Pluto cubra a gama de frequências, também é
possível receber de 70 MHz a 6 GHz.

O programa corre em Windows, em Mac com chip Apple e no Raspberry Pi. O Pluto
pode estar ligado ao mesmo computador ou a um Pi junto à parabólica, a que o
StyXmtr acede pela rede. O LogRunner, o livro de registo do mesmo autor, pode
juntar-se ao StyXmtr e partilhar o equipamento.

### O que o StyXmtr sabe fazer

* **Receção** em USB, LSB, CW, CW-R, AM, N-FM, nos modos de dados USB-D, LSB-D, CW-D e
  CW-R-D, e ainda RADE V1 e V2 (voz digital do FreeDV) e
  radiodifusão FM (WFM, só escuta).
* **Cascata grande** com plano de banda, spots DX e marcas de memória, e
  ainda uma vista de detalhe em torno do VFO e do áudio.
* **Correção pelo farol no QO-100**: o LNB deriva com a temperatura. O
  StyXmtr mede o farol continuamente e retira o desvio, só na receção. O
  StyXmtr não sincroniza o sinal de emissão.
* **Emissão** com compressor, cortador, largura de banda de emissão, roger
  beep, VOX com anti-VOX, equalizador de microfone, ajuda de sintonia e um
  voice-keyer com oito memórias.
* **Simplex nas bandas diretas**: enquanto emite nessas bandas, o recetor
  fica em silêncio e a cascata para.
* **VFO A e B**, split, RIT e XIT, teclas de memória, Auto-VFO e Auto-RIT.
* **Instrumentos** para sinal, relação sinal/ruído, potência de saída e
  temperaturas, e ainda um histórico do S-meter até uma hora.
* **Transcription** (experimental): o StyXmtr escreve o que se diz no QO-100
  e, se quiser, traduz para alemão ou inglês. Tudo é calculado no seu
  computador.
* **CW Decoder** (experimental): o StyXmtr escreve como texto o CW recebido, sem
  Internet e sem um segundo programa.
* **HamDRM** (experimental): transmitir e receber imagens digitais e ficheiros pequenos, como o EasyPal e o QSSTV.
  As partes em falta podem voltar a ser pedidas.
* **ALT-Modem** (experimental): trocar imagens e ficheiros pequenos entre dois StyXmtr, mais depressa do que com o HamDRM ou com menos sinal.
* **Farol multimédia** da AMSAT-DL: spots DX, boletins e ficheiros.
* **Saída para WSJT-X e FreeDV** no protocolo do `rigctld` do Hamlib, com via
  de áudio própria para os modos de dados.
* **Servidor TCI**: controlo e áudio para o WSJT-X numa única ligação, sem cabo
  virtual. E ainda dados I/Q para skimmers e programas de panorama.
* **Partilha com o LogRunner**: os dois programas trabalham ao mesmo tempo no
  mesmo Pluto.
* **Superfícies de controlo**: Logitech MX Creative Console e qualquer
  controlador MIDI, com aprendizagem e modelos prontos. A consola também
  funciona sem o Logi Options+, no Raspberry Pi tal como no Windows e no
  macOS.
* Interface em seis idiomas, tema claro e escuro.


## 2. Instalação

### 2.1 Windows

Execute `StyXmtr-<versão>-win64-setup.exe`. Sem outras escolhas, instala
apenas para a sua conta e não precisa de direitos de administrador. Se
partilhar o computador com outras contas, escolha «para todos os
utilizadores» na primeira caixa de diálogo.

O StyXmtr traz consigo a biblioteca do Pluto, a libiio. Para um Pluto na rede
não precisa de mais nada. Se o Pluto estiver ligado por USB e o Windows não o
reconhecer, instale o controlador USB da Analog Devices
(PlutoSDR-M2k-USB-Drivers).

O instalador pergunta logo no início pelo seu idioma. Na primeira
instalação, o StyXmtr adota também esse idioma para a sua interface. Pode
mudá-lo a qualquer momento em *Definições > Aparência*.

Uma atualização instala-se da mesma forma, e o instalador substitui a versão
anterior. O idioma escolhido no StyXmtr mantém-se, desde que escolha no
instalador o mesmo idioma da última vez. Se escolher outro, o StyXmtr passa
a usá-lo. Ao desinstalar, as suas definições e gravações mantêm-se, porque
não estão na pasta do programa.

### 2.2 Mac

Precisa do macOS 13.3 ou posterior num Mac com chip Apple (M1 ou mais
recente). A libiio vem dentro da aplicação, não é preciso instalar mais nada.

1. Descompacte `StyXmtr-<versão>-macos-arm64.zip` e arraste `StyXmtr.app`
   para a pasta *Aplicações*.
2. A Apple não autenticou o StyXmtr. Da primeira vez, clique na aplicação com
   o botão direito, escolha *Abrir* e confirme. Depois disso arranca
   normalmente.
3. O macOS pede acesso ao microfone e à rede local. O StyXmtr precisa de
   ambos: do microfone para emitir, da rede local para chegar ao Pluto e ao Pi
   junto à parabólica. Se recusou por engano, volte a ativar em *Definições do
   Sistema > Privacidade e segurança*. Se a rede local continuar a não
   funcionar, desative aí o StyXmtr, volte a ativá-lo e reinicie-o.

Para emitir, ligue o Mac à rede por cabo, se puder. Por Wi-Fi, o fluxo de
dados para o Pluto tem facilmente falhas, e ouvem-se no sinal emitido.

### 2.3 Raspberry Pi e PC com Linux

Precisa do Raspberry Pi OS de 64 bits. Descompacte o arquivo e execute o
script de instalação:

```
tar xzf StyXmtr-<versão>-linux-arm64.tar.gz
bash StyXmtr/install.sh
```

O script obtém os pacotes necessários (Qt 6 e libiio0), coloca o programa em
`~/Programme/StyxMTR` e acrescenta-o ao menu de arranque em *Hamradio*. Uma
versão já existente é posta de lado pelo script, não apagada. Para a Logitech
MX Creative Console cria uma regra udev, para que o StyXmtr possa ler o keypad
e o dialpad sem direitos de administrador. Para isso pede uma vez a
palavra-passe de sudo (secção 9.5).

Num PC com Linux (x86_64) funciona da mesma forma. O arquivo certo depende do
Qt do seu sistema. Debian 13, LMDE 7, Ubuntu 26.04 e o Linux Mint 23, que nele
se baseia, trazem Qt 6.8 ou mais recente; aí use
`StyXmtr-<versão>-linux-x64.tar.gz`. Linux Mint 22 e Ubuntu 24.04 só têm Qt 6.4.
Para eles existe `StyXmtr-<versão>-linux-x64-qt.tar.gz`. Traz o seu próprio Qt
e por isso tem cerca de 140 MB. O script só obtém então as bibliotecas do
sistema de que o Qt precisa. Se escolher o arquivo errado, o script diz-lhe
qual é o certo. A procura de uma versão nova também se mantém no tipo que
instalou.

A partir da versão 0.8.1b10, o StyXmtr desenha a sua janela no Pi sem o chip
gráfico, só com o processador. Parece ao contrário, mas está medido: o StyXmtr
pinta a cascata e o espectro com o processador de qualquer forma, e com o chip
gráfico teria de carregar cada imagem pronta mais uma vez. Sem o chip gráfico,
o StyXmtr precisa a 0,768 MS/s de cerca de meio núcleo de CPU em vez de quase seis
décimas, com as mesmas imagens por segundo. Se mesmo assim quiser o chip
gráfico, inicie o StyXmtr com `QSG_RHI_BACKEND=opengl ~/Programme/StyxMTR/styxmtr`. No Windows,
no macOS e nos PC com Linux nada muda.

Se o Pi funcionar sem ecrã junto ao Pluto na parabólica, basta o serviço:

```
bash StyXmtr/install.sh --service-only
```

Assim, `styxmtr-service` arranca sempre que o Pi é ligado e espera pelo
StyXmtr ou pelo LogRunner no PC, na porta 52100. O script mostra no fim a
chave para a ligação. Também a encontra em
`~/StyXmtr/PlutoService/schluessel.txt`.

O serviço cria a chave sozinho no primeiro arranque, uma sequência aleatória
de 32 caracteres. Por isso, no Pi não há nada a introduzir. Só precisa dela no
PC: no StyXmtr em *Definições > Rádio > Pluto através da StyXmtr-Bridge*
(secção 3.1), no LogRunner nas definições de ligação. Ambos a memorizam, por
isso introdu-la só uma vez. Se já não a tiver à mão, um comando no Pi
mostra-a, também a partir de um PC por SSH:

```
cat ~/StyXmtr/PlutoService/schluessel.txt
```

A chave mantém-se até apagar o ficheiro. Então o serviço cria uma nova no
arranque seguinte, e cada PC tem de a introduzir de novo. É assim que deixa de
fora, por exemplo, um PC que já não deve ter acesso.

Se no Pi já correr o serviço do LogRunner, o script não instala um segundo ao
lado, porque ambos usam a mesma porta. Pergunta se deve desligar o serviço do
LogRunner. Aliás, o StyXmtr no PC liga-se igualmente bem ao serviço do
LogRunner.

#### StyXmtr-Bridge: o Raspberry Pi 5 como ponte para o computador da estação

Se o ADALM-Pluto ou um dos seus parentes estiver montado perto da antena
parabólica, a ligação ao computador da estação faz-se normalmente por um cabo
Ethernet. Com a StyXmtr-Bridge, o StyXmtr também permite fazer esta ligação
por WLAN. O Raspberry Pi 5 trata então de todo o processamento do sinal e
envia ao computador da estação apenas a cascata, o espectro e o áudio. A 0,768
MS/s, o volume de dados desce assim para cerca de um doze avos. O StyXmtr no
computador da estação serve então apenas para a visualização, o comando e a
entrada e saída de áudio.

Para usar a função no PC, escolha *Pluto através da StyXmtr-Bridge* (secção 3.1).
Como o Pluto e o Raspberry Pi 5 estão ligados diretamente por um cabo de rede
e nenhum router distribui endereços, ambos precisam de um endereço IP fixo. Se
a sua WLAN usar a mesma gama de endereços que o Pluto, por exemplo ambos em
192.168.1.x, a tomada RJ45 do Pi tem de ser configurada para comunicar apenas
com o Pluto. Com o NetworkManager do Raspberry Pi OS fica assim, para um Pluto
em 192.168.1.100 e o Pi em 192.168.1.10:

```
sudo nmcli con add type ethernet ifname eth0 con-name pluto-koffer \
  ipv4.method manual ipv4.addresses 192.168.1.10/32 \
  ipv4.routes "192.168.1.100/32" ipv4.never-default yes ipv6.method disabled
sudo nmcli con modify "Ligação com fios 1" connection.autoconnect no
sudo nmcli con modify <a sua WLAN> 802-11-wireless.powersave 2
```

A segunda linha desliga o perfil de cabo anterior, que espera por um router.
Num Raspberry Pi OS em alemão chama-se «Kabelgebundene Verbindung 1», em
inglês «Wired connection 1». A terceira linha desliga a poupança de energia
da WLAN, para que o fluxo de dados constante para o PC não encrave.

Isto é o que passa pelas ligações. Medimo-lo a 19 de dezembro de 2026 com um
Pi 5, um Pluto a 0,768 MS/s e uma WLAN na banda dos 5 GHz com uma velocidade
de ligação de 540 Mbit/s, durante 30 a 60 segundos de cada vez:

| | Receção | Emissão |
|---|---|---|
| Cabo Pluto → Pi | 25,6 Mbit/s | 25,7 Mbit/s |
| Cabo Pi → Pluto | 25,3 Mbit/s | 25,3 Mbit/s |
| WLAN Pi → PC | 2,1 Mbit/s | 1,9 Mbit/s |
| WLAN PC → Pi | 0,13 Mbit/s | 0,4 Mbit/s |
| Pi, os quatro núcleos de CPU juntos | 16 % | 15 a 21 % |
| StyXmtr no PC com Windows, através do Pi com a StyXmtr-Bridge | 16 % de um núcleo de CPU | 17 % de um núcleo de CPU |
| StyXmtr no PC com Windows, Pluto diretamente no PC | cerca de 38 % de um núcleo de CPU | não medido |

No cabo nada muda ao emitir. O StyXmtr mantém sempre aberto o fluxo de
emissão para o Pluto, em receção ele vai apenas em silêncio. Pela WLAN passa
cerca de um doze avos dos dados em bruto, porque o Pi só envia o resultado
final. Ao emitir junta-se o seu microfone no sentido contrário. Mesmo assim o
Pi está ocupado no máximo a um quinto, e a WLAN usa menos de um por cento da
sua velocidade de ligação. Se a WLAN enfraquecer, por exemplo porque o Pi
está numa caixa fechada junto à antena ou longe do router, a margem continua a
ser larga.

A ponte alivia claramente o PC. Numa comparação direta, com o mesmo layout e
a baliza sincronizada num PC com Intel Core i5-13600K, o StyXmtr precisou de
13 % de um núcleo de CPU através do Pi e de cerca de 38 % com o Pluto
diretamente no PC. Ao PC fica assim cerca de um terço, porque a baliza, o QTOC
e a baliza multimédia são então calculados pelo Pi. Num PC rápido quase não se
nota; num portátil ou mini PC, sim.

Para os cerca de 2 Mbit/s, o WLAN integrado do Pi 5 é suficiente. Só precisa
de um adaptador WLAN USB se o alcance não chegar, por exemplo porque o Pi está
lá fora, junto à parabólica. Nesse caso escolha um adaptador cujo driver já
esteja no kernel Linux. Nós usámos um TP-Link Archer T3U Plus (chip RTL8812BU,
driver `rtw88_8822bu`). O Raspberry Pi OS reconhece-o sem software adicional.
Já os adaptadores Realtek mais recentes com Wi-Fi 6 ou 7 muitas vezes ainda
não funcionam de forma fiável em Linux, porque o driver USB deles é ainda
muito recente.

Mantenha o WLAN na banda dos 5 GHz sempre que puder. O uplink do QO-100 fica
em 2400 MHz, logo abaixo do canal WLAN 1. Se o Pluto transmitir com um
amplificador ao lado do Pi, pode saturar o recetor de 2,4 GHz do adaptador, e
a ligação cai precisamente durante a emissão. Notámos mais uma coisa: o
adaptador TP-Link funcionava na perfeição em 5 GHz, mas em 2,4 GHz perdia a
ligação ao fim de poucos segundos, porque aí recebia muito pior. Um adaptador
com o mesmo chip de outro fabricante aguentou em 2,4 GHz no mesmo sítio.
Experimente por isso o seu adaptador na banda que quer mesmo usar, antes de
levar o Pi para a parabólica.

O WLAN integrado desliga-se com esta linha no fim de
`/boot/firmware/config.txt`:

```
dtoverlay=disable-wifi
```

Depois de reiniciar, o adaptador chama-se `wlan0`. Um perfil WLAN que tenha
criado antes para o adaptador como `wlan1` tem de passar para esse nome.
Verifique antes que consegue chegar ao Pi através do adaptador. Caso
contrário, só lá chega com ecrã e teclado ou através do cartão SD.

### 2.4 Versão nova

Ao arrancar, o StyXmtr consulta o GitHub para ver se há uma versão mais
recente. Se houver, a barra de estado mostra-a a verde em baixo à direita, por
exemplo *Nova versão 0.7.1b1*. Um clique abre *Definições > Sobre*.

![Definições, página Sobre. Ao lado do logótipo, o StyXmtr procura uma versão nova.](images/pt/settings_about.png)

Aí, **Transferir** guarda o ficheiro certo para o seu computador na pasta de
transferências. Uma barra mostra o progresso, e **Cancelar** interrompe-o. O
GitHub indica uma soma de verificação para cada ficheiro, e o StyXmtr usa-a
para verificar a transferência. Se o ficheiro chegar danificado, o StyXmtr
descarta-o e basta transferi-lo outra vez.

No Windows, **Instalar** inicia o instalador e o StyXmtr fecha-se. O instalador
substitui a versão antiga como na secção 2.1, e as suas definições mantêm-se.

No Linux, ou seja, no Pi e num PC, **Instalar** descomprime o arquivo e o
StyXmtr fecha-se. Depois o `install.sh` instala a nova versão sem perguntar
nada e inicia-a. Demora alguns segundos. Um serviço configurado continua a
funcionar como antes. Se a nova versão precisar de um pacote do sistema que
ainda falta, abre-se um terminal com o `install.sh` habitual, e aí escreve a
palavra-passe do sudo. A versão anterior fica como `~/Programme/StyxMTR.alt-…`;
as mais antigas são apagadas pelo `install.sh`. O que aconteceu durante a
atualização está em `~/.cache/styxmtr-update.log`.

No Mac, **Mostrar na pasta** mostra-lhe o ficheiro. Depois instala-o como na
secção 2.2.

**Verificar agora** consulta o GitHub de imediato. **Ver no GitHub** abre a
página da versão nova, onde está o que mudou. Se não quiser que o StyXmtr vá à
Internet ao arrancar, tire a marca de *Procurar uma nova versão ao iniciar*.
Sem Internet o StyXmtr fica calado. Só *Sobre* indica então que o GitHub não
estava acessível.


## 3. O primeiro arranque

No primeiro arranque, o StyXmtr funciona com um **transponder simulado**. Vê
os faróis do QO-100 e um tom, e nada disso vem de um equipamento real. Assim
pode experimentar tudo com calma.

### 3.1 Ligar o Pluto

Os seus equipamentos criam-se como **rádios** em *Definições > Rádio*. Um clique no campo da ligação, na barra de estado, leva-o diretamente lá.
Usa-se sempre um só rádio, o que está escolhido no topo da lista.

O **transponder simulado** está sempre presente. Não precisa de equipamento,
serve para experimentar e não se pode alterar nem apagar. Se já usava o
StyXmtr, encontra o seu Pluto com todos os valores como rádio pronto, e também
uma StyXmtr-Bridge já configurada.

* **Novo** cria um rádio. Começa com −20 dBm de potência máxima e sem
  calibração.
* **Copiar** leva tudo do rádio escolhido, exceto a calibração e a correção do
  relógio, que só valem para um determinado equipamento.
* **Apagar** remove o rádio escolhido de imediato, sem perguntar.

Cada rádio tem:

* **Nome**: o que quiser. Se o campo ficar vazio, o StyXmtr usa o modelo e o
  endereço.
* **Modelo**: ADALM-Pluto, Pluto Plus, LibreSDR, RTL-SDR ou Airspy HF+
  Discovery (ver abaixo).
* **Tipo**: emissor ou recetor. Com um recetor, o StyXmtr nunca emite, mesmo
  que o equipamento pudesse. Desaparece então tudo o que só serve para emitir: o
  grupo de emissão, os instrumentos TX, Split e XIT, as secções Audio, Transmit e
  Voice-Keyer, o controlo do microfone, as colunas de envio do HamDRM e do
  ALT-Modem e, nas definições, por exemplo a potência máxima, o pedal e o
  manipulador CW. As teclas do controlador MIDI e da consola que emitiriam não
  fazem nada. As suas atribuições e colunas ficam guardadas e voltam com o
  próximo emissor.
* **Frequências**: o que o equipamento deve receber, entre 70 e 6000 MHz.
  Referem-se ao equipamento, ou seja, atrás do conversor: com um LNB comum, o
  QO-100 chega a cerca de 740 MHz. Não desbloqueiam outras faixas de emissão.
  A seleção de banda só mostra as bandas incluídas. Pode emitir em 2 m, 70 cm,
  23 cm, 13 cm e QO-100. As outras bandas de radioamador, de 2200 m a 6 cm, são
  só para receber. Entre as bandas aparece *Band ---*.
* **Ligação** e **Endereço**: por *USB*, o Pluto apresenta-se como dispositivo
  de rede, normalmente em `ip:192.168.2.1`. Com cabo de rede (*Ethernet*) tem o
  endereço que o seu router lhe atribuir. Pode omitir o «ip:» à frente.
  *StyXmtr-Bridge* é o Pi junto à parabólica, com o seu endereço
  (`plutopi.local` ou, por exemplo, `192.168.1.50:52100`) e a chave de
  `~/StyXmtr/PlutoService/schluessel.txt` no Pi. Em *Dispositivo* consta então
  onde a Bridge encontra o Pluto.
* **Modo**: *Duplex* ou *Simplex*. Em duplex, ao emitir no QO-100 ouve-se a si
  próprio pelo satélite. Em simplex, a receção cala-se durante a emissão, a
  cascata e o S-meter param, e os recetores de memória também. É útil quando a sua
  estação não consegue receber enquanto emite. O equipamento continua a trabalhar
  nos dois sentidos, por isso o simplex não substitui uma comutação de antena. O
  StyXmtr continua a seguir a baliza. O autoteste no HamDRM e no ALT-Modem e o
  ajuste TX precisam de duplex.
* **Saída PTT**: o que comanda o amplificador, ver abaixo.

O StyXmtr memoriza ainda para cada rádio: frequência do VFO, modo, uma largura
de filtro ajustada à mão, correção do relógio, taxa de amostragem, potência
máxima, potência e potência de Tune, buffer de emissão, modo 2R2T e antenas,
calibração, ganho de RF, HW AGC, conversores, offsets, correção pela baliza, nível
sem baliza e os relés USB. Tudo o resto vale para todos os rádios.

Ao mudar de rádio, o StyXmtr fecha a ligação e espera por *Ligar*. Depois, o
VFO volta à última frequência que usou com esse rádio, no mesmo modo. Da
primeira vez, um rádio novo fica com a frequência e o modo do anterior. Se não
conseguir receber essa frequência, o VFO começa no início da sua faixa. Durante
a emissão, a mudança está bloqueada. Tipo, frequências e ligação alteram-se com
a ligação fechada.

*Ligar* abre o equipamento. Com a ligação aberta, o botão passa a *Desligar* e
fecha-a. Mais rápido é **Connect**, à esquerda na barra de estado,
que com a ligação aberta passa a **Disconnect**. O StyXmtr lembra-se do último
rádio usado e recomeça com ele no arranque seguinte.

#### A saída PTT do rádio

Com *Firmware*, o Pluto comuta ele próprio a sua saída PTT assim que o StyXmtr
emite. É o que faz, por exemplo, o firmware PlutoDVB2. O Pluto Plus oferece ainda
*MIO0 (Pluto Plus)*: o StyXmtr comuta então diretamente o optoacoplador do
equipamento. Só funciona pela rede, com uma ligação cifrada (SSH) e uma chave em vez
de uma palavra-passe. Prepara-se uma única vez:

1. Criar uma chave sem palavra-passe: `ssh-keygen -t ecdsa -f pluto_ecdsa`. Ambos os
   ficheiros vão para a pasta `.ssh` da sua pasta de utilizador. Tem de ser ECDSA, o
   Pluto não conhece Ed25519.
2. Entrar com `ssh root@` e o endereço do Pluto e acrescentar lá o conteúdo de
   `pluto_ecdsa.pub`: `mkdir -p /root/.ssh` e depois
   `echo 'conteúdo do ficheiro' >> /root/.ssh/authorized_keys`.
3. Executar `device_persistent_keys` no Pluto. Caso contrário, a chave desaparece no
   próximo reinício do Pluto.

Com a StyXmtr-Bridge, a chave vai para o Pi, porque é ele que comuta.

*Testar PTT* ativa a saída durante meio segundo, sem RF. Um amplificador ligado passa
entretanto a emissão. O teste só funciona sem ligação e não através da Bridge. Se o
StyXmtr não chegar à saída, não emite e indica o motivo.

Os relés USB comutam adicionalmente a esta definição. Encontram-se em **Controlo IO**.

#### Um recetor RTL-SDR

Também um recetor USB com RTL2832 serve de rádio. Crie um rádio com **Novo** e
escolha o modelo **RTL-SDR**. Só pode receber, por isso o tipo é fixo. Como
endereço, `rtl:0` é o primeiro recetor e `rtl:1` o segundo. Se tiver vários, use
antes o número de série, por exemplo `rtl:00000001`. Assim o StyXmtr encontra-o
também noutra porta.

O StyXmtr fala com o recetor através da biblioteca librtlsdr, que não vem
incluída:

* **Windows**: coloque `rtlsdr.dll` (64 bits) e `libusb-1.0.dll` na pasta
  `StyXmtr\RTL` da sua pasta de utilizador. O recetor precisa também do
  controlador WinUSB, que o programa Zadig instala.
* **Raspberry Pi e Linux**: o pacote `librtlsdr2`, em sistemas mais antigos
  `librtlsdr0`.
* **Mac**: `brew install librtlsdr`.

O recetor também pode estar no computador da StyXmtr-Bridge, por exemplo no
Raspberry Pi. Escolha então *StyXmtr-Bridge* como **Ligação**. O endereço e a
chave são os da Bridge, e em *Dispositivo* fica o recetor, por exemplo `rtl:0`.
Neste caso a biblioteca librtlsdr tem de estar no computador da Bridge. Se lá
houver também um Pluto, crie para ele um rádio próprio e mude com a seleção.

Isto é diferente do Pluto:

* As frequências vão de 24 a 1766 MHz. É até onde chegam os sintonizadores R820T
  e R828D, outros recetores alcançam menos. O QO-100 funciona com um LNB comum.
* As taxas de amostragem são 0,768, 1,344 e 2,304 MS/s. Num teste, mais do que
  isso não chegava completo.
* O StyXmtr escreve a correção do relógio em cada ligação, porque o recetor a
  esquece. Os modelos simples desviam-se muitas vezes algumas dezenas de ppm.
* O ganho de RF avança nos passos do sintonizador.
* No Windows, o recetor continua ocupado depois de *Desligar* até fechar o
  StyXmtr. Só então outro programa o pode usar.
* Sem farol, o S-meter é só indicativo. A sua referência vem do Pluto. Ajuste-o
  com um sinal conhecido em **Nível sem farol**.

Se escolher o modelo RTL-SDR num Pluto existente, o StyXmtr guarda o endereço e
os valores dele e repõe-nos assim que voltar ao modelo anterior. O tipo fica
então em recetor até o mudar.

**Atenção:** desligue a antena do recetor quando emitir por perto com outro
equipamento. Demasiada potência destrói a entrada dele.

#### Um Airspy HF+ Discovery como recetor

Para ondas curtas e abaixo, um Airspy HF+ Discovery é adequado. Crie um rádio
com **Novo** e escolha o modelo **Airspy HF+ Discovery**. Também só pode receber
e fica sempre em USB. O endereço `airspyhf:0` é o primeiro. Se tiver vários, use
o número de série.

O StyXmtr fala com ele pela biblioteca libairspyhf, que não vem incluída:

* **Windows**: ponha `airspyhf.dll` (64 bits) e as DLL que a acompanham
  (`libusb-1.0.dll` e `pthreadVC2.dll`) na pasta `StyXmtr\AIRSPY` da sua pasta
  de utilizador.
* **Raspberry Pi e Linux**: o pacote `libairspyhf1`.
* **Mac**: `brew install airspyhf`.

O que muda em relação ao Pluto:

* Recebe de 0,5 kHz a 31 MHz e de 60 a 260 MHz. Entre eles e acima não recebe
  nada, nem o QO-100 com um LNB comum.
  Se rodar o VFO para dentro desse intervalo, ele salta para o outro lado. O
  StyXmtr recusa uma frequência escrita dentro dele.
* A taxa de amostragem é sempre 0,768 MS/s.
* Vem calibrado de fábrica. A sua correção do relógio soma-se ao valor de
  fábrica, o StyXmtr não altera nada no equipamento de forma permanente.
* O ganho de RF anda em passos de 6 dB, o mais alto liga o pré-amplificador.
* Até 30 MHz, S9 é −73 dBm. A referência vem do Pluto e aqui é só indicativa.
  Ajuste-a com um sinal conhecido em **Nível sem farol**.

Desligue também a antena dele quando emitir por perto.

### 3.2 A configuração

Se o LogRunner já tiver uma configuração do Pluto
(`~/LogRunner/plutotrx/AdalmPluto.json`), o StyXmtr lê os seus valores: LNB,
taxa de amostragem, ganho, potência de emissão e assim por diante. O StyXmtr
nunca escreve neste ficheiro. Um ficheiro próprio indica-se com
`--config <ficheiro.json>`.

O StyXmtr guarda as suas definições num ficheiro da sua pasta de utilizador:
`~/StyXmtr/StyXmtr.ini`, no Windows `C:\Users\<nome>\StyXmtr\StyXmtr.ini`. Aí
ficam a frequência, o modo, os presets do equalizador, a última ligação e
tudo o resto que definir no StyXmtr. Pode fazer uma cópia de segurança,
copiá-lo para outro computador ou apagá-lo para recomeçar do zero, com o
StyXmtr fechado. Em cada arranque o StyXmtr deixa ao lado uma cópia `StyXmtr.ini.bak`. Se perder definições, feche o StyXmtr e mude o nome da cópia para `StyXmtr.ini`. Se ao arrancar o ficheiro tiver menos de metade das entradas da cópia, a cópia antiga fica como está. O StyXmtr não usa o registo. *Definições > Sobre* mostra onde está tudo.

### 3.3 Permitir a emissão

A emissão vem permitida de fábrica. Se a quiser bloquear, por exemplo para
uma demonstração, arranque o StyXmtr com `--no-tx`:

```
styxmtr --no-tx
```

A potência máxima com que o StyXmtr emite define-se com *Potência máxima* em
*Definições > Rádio* (capítulo 10). Se o Pluto estiver ligado, o
StyXmtr volta a ligar-se brevemente após uma alteração, nunca a meio de uma
emissão. No QO-100 a regra é: o seu sinal deve chegar mais fraco do que o farol.
Comece baixo e vá subindo.


## 4. A janela principal num relance

À esquerda está a cascata grande, com a indicação de frequência por baixo.
Mais abaixo abrem-se as secções de que precisa no momento, como *Detalhe* ou
*Áudio*. À direita está a barra lateral com instrumentos, banda e modo, VFO,
volume e o PTT. Em baixo de tudo está a barra de estado.

![A janela principal no QO-100 com o tema claro. O farol está sincronizado e a escala está em S.](images/pt/main_qo100.png)

### 4.1 A barra lateral

![A barra lateral com instrumentos, banda, VFO, volume e PTT.](images/pt/sidebar.png)

O botão **<** em cima à direita, por cima do bandscope, recolhe a barra lateral. A cascata ocupa então toda a largura da janela e o botão mostra **>**. Um clique nele traz a barra lateral de volta. O StyXmtr lembra-se se está aberta. Sem a barra lateral também falta o botão PTT; pode continuar a transmitir com a tecla ^ e pelas outras vias de PTT. Enquanto a barra lateral está recolhida, o StyXmtr mostra os instrumentos em cima à direita no espectro: o grupo RX ao receber, o grupo TX ao transmitir, sem o grupo Estado. As barras seguem o estilo de indicadores que escolheu (ponto 4.2).

No topo estão os **Instrumentos** (ponto 4.2). Por baixo há quatro
listas para banda, modo, filtro e NR. Não têm título: cada valor diz a que
pertence, *Band 13cm/3cm*, *Mode USB*, *Filter FIL 2*, *NR Off*. Se o seu
Pluto tiver duas entradas e duas saídas (firmware `2r2t`), por cima de Band
fica *ANT RX1/RX2* e por cima de Mode *ANT TX1/TX2* (pontos 5.5 e 7.2). Ambos só aparecem com o **modo 2R2T** ligado em *Definições > Rádio*. Por
baixo estão **Auto notch** e **HW AGC** e depois o **Squelch** (ponto 5.7). Segue-se um campo para a
frequência com a unidade ao lado (Hz, kHz ou MHz): escreva a frequência e
prima Enter. Pode separar os milhares com espaços, como na indicação grande,
por exemplo `10 489 750` em kHz, ou com pontos. Uma unidade escrita no fim (`145,5 MHz`,
`145500k`) prevalece sobre a lista. Não precisa de pontos nem vírgulas: se a unidade escolhida não der
uma frequência que o StyXmtr receba, o campo usa a que der. `144` passa a
144 MHz, `144300` a 144,300 MHz, `10489750` a 10489,750 MHz. Depois vêm os botões do VFO com RIT, XIT, Auto-VFO e Auto-RIT
(capítulo 6) e, a seguir, as teclas **AF-Set 1** e **AF-Set 2** (os conjuntos AF), por baixo o **Volume**, com a legenda *AF*, e **MIC**, e no fundo AF Mute e Mic Mute.

Um conjunto AF é um par de altifalante e microfone, por exemplo os
auscultadores, ou o microfone de secretária com os altifalantes do PC. Que
dispositivos pertencem a cada conjunto escolhe em *Definições > Áudio* (capítulo
10). Um clique na tecla muda de imediato, e a tecla do conjunto ativo fica
realçada. Ao passar o rato por cima, mostra os seus dispositivos. Com o conjunto
mudam também o volume e tudo o que está na secção Áudio (ponto 7.3). **MIC** é o
ganho do microfone da secção Áudio, aqui outra vez à mão.

Os modos que a lista **Modo** oferece escolhem-se em
*Definições > Aparência* (capítulo 10).

Quatro botões mudam as coisas depressa. **AF Mute** desliga o áudio de
receção; em USB-D, LSB-D, CW-D e CW-R-D está bloqueado, porque aí o programa
recebe sempre a receção. **Mic Mute** silencia o microfone: o StyXmtr emite então silêncio e o
VOX não comuta. **VOX** e **Roger beep** ligam e desligam estas duas
funções. Com VOX não há roger beep. **Roger beep** liga o tipo escolhido por
último na secção Áudio: o tom Quindar ou a CW ID. O botão tem o nome desse
tipo: **Roger beep** com o tom Quindar, **CW ID** com a CW ID.

Por cima, sob o título Transmit, **PWR** define a potência de emissão, na mesma
escala que a potência TX-Tune (ponto 7.1). Ao lado vê logo quantos dBm isso dá.
O que significa 100 % define-o a potência máxima em *Definições > Rádio* (capítulo 10). Com PWR todo à direita, vê aí a potência máxima em dBm. Se
alterar a potência máxima durante uma emissão, o StyXmtr volta a ligar-se assim
que a emissão termina.

O botão grande **PTT** alterna entre receção e emissão e fica vermelho
enquanto emite. Por baixo estão os botões das secções, em dois grupos um
por baixo do outro, cada um por ordem alfabética. A **fila de painéis
1** reúne as visualizações Beacon sync, Detail, MM beacon e S-Plot, a **fila de
painéis 2** tudo o que vai de Audio a Voice-Keyer. Um clique abre uma secção,
um segundo clique fecha-a. No Def#2 e no Def#3 as duas filas ficam antes como
barras por cima das secções (ponto 4.5).

Todos os botões e os valores das listas da janela principal são iguais em
todas as línguas, em inglês. Um colega com o StyXmtr em francês vê os mesmos
botões. Títulos, legendas, dicas e a janela *Definições* seguem a língua
escolhida. A tabela do ponto 4.4 diz que botão abre cada secção.

Se a janela ficar estreita, a frequência grande passa para cima dos controlos
da cascata. Assim tudo cabe num ecrã com 1280 píxeis de largura
se recolher a coluna Memory no bordo esquerdo. Expandida, o StyXmtr
precisa de pouco menos de 1600 píxeis.

### 4.2 Instrumentos

Os instrumentos formam três grupos. **RX** para a receção: AF, Nível, S e
S/N. **TX** para a emissão: ALC, MIC, PO e PTT. **Estado** para o Pluto:
Farol, FPGA e RF. O título **Instrumentos** fica por cima do bandscope grande,
à altura da primeira fila de marcadores de memória.

**S** mostra a intensidade do sinal. No QO-100 o StyXmtr calibra-a pelo
farol: o farol conta como S9, medido como a sua potência repartida por igual
pelos seus 800 Hz. Assim o S9 fica estável, mesmo quando o traço do farol
pulsa ao ritmo dos seus dados. Um sinal SSB tão forte como o farol mostra
cerca de S9, uma portadora da mesma potência bastante mais. Se puser a
unidade em dBm ou dBµV, o StyXmtr iguala o farol a −93 dBm. Esses valores são
uma escala ligada ao farol, não um nível medido na entrada. Em 2 m, 70 cm,
23 cm e 13 cm vale S9 = −93 dBm segundo a IARU Região 1, referido a uma
portadora não modulada na entrada. Aí o StyXmtr estima o nível a partir do ganho de RF,
veja o capítulo 10. **S/N** é a relação sinal/ruído no filtro. Mais exatamente é (S+N)/N, sinal e ruído juntos contra o ruído sozinho, por isso um ponto livre mostra cerca de 0 dB. A indicação faz a média de 0,3 s e nunca desce abaixo de 0,0 dB, porque um valor menor seria só a oscilação do ruído. Depois da calibração a referência de ruído segue o ganho de RF, portanto pode alterá-lo depois. A largura do filtro (FIL 0 a FIL 3) também conta, porque o StyXmtr ajusta a referência de ruído à largura de banda de ruído do filtro escolhido. Um sinal estreito, como um farol ou uma portadora de CW, mostra por isso mais S/N com um filtro estreito, tal como também se ouve mais claro. Compare valores apenas se foram medidos com o mesmo filtro.
Durante a emissão, **PO** mostra a potência de pico na saída do Pluto em dBm e **ALC** a regulação que protege
o emissor da sobremodulação. PO fica 6 dB abaixo da potência ajustada: com 0 dBm e Tune com seno, PO mostra −6 dBm. Não é um erro. A potência ajustada vale para amostras de emissão em escala total (0 dBFS), mas o StyXmtr só as leva até −6 dBFS e guarda essa margem contra a sobremodulação. PO calcula a potência a partir do ajuste e do pico das amostras de emissão, por isso mostra o que o Pluto fornece de facto. Um medidor de potência na saída também deve indicar cerca de 6 dB a menos. **RF** e **FPGA** são temperaturas no interior do
Pluto em °C. Se aquecer no verão junto à parabólica, vê-o primeiro aqui.

**PTT** mostra quanto tempo resta até ao temporizador PTT (secção 10). Na
receção a barra está cheia; na emissão encolhe para a esquerda. Verde quer
dizer que resta pelo menos metade, amarelo menos de metade, vermelho os últimos
5 por cento. Se o temporizador PTT estiver em 0, a barra não aparece.

**MIC** mostra o nível do microfone ou do áudio de emissão, **AF** o áudio de
receção na placa de som. Em ambos, 0 dB = −18 dBFS. dBFS significa
«decibéis abaixo da escala completa»: 0 dBFS é o valor mais alto que o sistema
consegue representar, e tudo o que está abaixo é negativo. **Nível** mostra o
nível de receção no filtro de canal, antes de a regulação atuar. **Farol**
indica com um ponto colorido se a correção pelo farol está a funcionar.

Em Definições > Aparência escolhe o aspeto dos instrumentos. **Instrumentos**
tem duas caixas que pode marcar sozinhas ou juntas. De fábrica ambas estão
desmarcadas e todos os grupos ficam sem título. *Nomes de grupo* coloca RX, TX
e Estado por cima, à esquerda. Com *Alternar grupo RX/TX* vê só RX na receção e
só TX na emissão; Estado fica sempre. O espaço tem a altura do maior dos dois
grupos, para que nada salte por baixo. Com as duas caixas marcadas, o grupo
visível mantém o seu nome. **Indicadores de nível** vale para
todas as barras, incluindo o VU meter de Áudio. *Segmentos* divide todas as barras da mesma forma, em casas estreitas de 4 px. *Contínua* mostra as zonas de cor sem divisão como fundo, e um único traço acompanha o nível. *Barra* tem o mesmo fundo, mas preenche-o em claro de 0 até ao nível, sem falhas. **Inércia dos indicadores** acalma as
barras. *Sem* mostra cada leitura de imediato; é a definição de fábrica.
*Média* sobe de imediato e desce em cerca de 300 ms, mais ou menos como um VU
meter. *Forte* sobe em cerca de 100 ms e desce em cerca de 1,5 s. A marca de
pico segue sempre o valor real. PTT, RF e FPGA não têm inércia.

### 4.3 A barra de estado

Na extremidade esquerda está o rádio em uso. Um clique nele abre a página
*Rádio* das definições. Se o nome for demasiado longo, o rato mostra-o por
inteiro. Ao lado há dois botões. **Connect** abre a ligação definida em *Rádio*. Com ela aberta, o botão passa a **Disconnect** e fecha-a;
uma emissão em curso termina. Ao lado, **Settings** abre as definições.

Segue-se a ligação com um ponto: verde significa aberta,
amarelo «a abrir», cinzento fechada. Um clique nela abre *Rádio*.
Seguem-se a frequência e o modo. Enquanto emite, aparece aí um **On Air**
vermelho.

Depois vem o fluxo de dados: a taxa de amostragem, os blocos perdidos e as
falhas de áudio. Se estes números subirem, algo está a encravar entre o Pluto
e o computador. Seguem-se o estado do farol e as mensagens de erro. Se o
StyXmtr recusar emitir, aparece aí também o motivo, por exemplo que a
frequência cai sobre um farol. Na extremidade direita aparecem *Nova versão*,
se houver, e **Exit** em ecrã inteiro.

### 4.4 As secções

| Secção | Botão | Conteúdo | Ponto |
|---|---|---|---|
| Áudio | Audio | microfone, equalizador, VOX, silenciar RX, roger beep, CW ID | 7.3 |
| Bandscope | Bandscope | resolução, velocidade, função de janela, cores, zoom, picos | 5.3 |
| CW Decoder | CW Decoder | escrever como texto o CW recebido | 5.9 |
| Detalhe | Detail | espetro e cascata em torno do VFO e do áudio | 5.4 |
| Farol MM | MM beacon | farol multimédia | 8.3 |
| FreeDV | FreeDV | RADE V1 e V2 | 7.6 |
| HamDRM | HamDRM | transmitir e receber imagens digitais e ficheiros pequenos | 7.8 |
| ALT-Modem | ALT-Modem | trocar imagens e ficheiros pequenos mais depressa ou com menos sinal, só entre StyXmtr | 7.9 |
| Memory | Memory | teclas de memória | 6.4 |
| Receção | Receive | HW AGC, ganho de RF, filtro, NR, notch, desvio FM | 5.5 |
| Recording | Recording | gravar a receção, transmitir gravações, gravar e reproduzir I/Q | 7.7 |
| S-Plot | S-Plot | evolução da intensidade do sinal | 5.6 |
| Sinc. farol | Beacon sync | farol central, desvio, estado | 8.1 |
| Transmissão | Transmit | potência, compressor, largura de banda | 7.2 |
| Transcrição | Transcription | transcrever e traduzir a receção | 5.8 |
| Tune | Tune | ajuda de sintonia | 7.1 |
| Voice-Keyer | Voice-Keyer | oito memórias de voz | 7.5 |

Sinc. farol, Detalhe, Farol MM e Gráfico do S-meter formam a **fila de painéis
1**, todas as outras a **fila de painéis 2**. Sinc. farol e Farol MM só
aparecem enquanto o StyXmtr trabalha no QO-100, e
FreeDV só com a biblioteca RADE. O StyXmtr lembra-se de que secções estavam
abertas.

### 4.5 Duas formas base

Em *Definições > Aparência* escolhe como as secções por baixo da cascata são
dispostas. O Def#1 tem uma forma base, o Def#2 e o Def#3 a outra. Um layout próprio fica com a forma base do layout a partir do qual o guardou.

No **Def#1** todas as secções ficam umas por baixo das outras e toda
a janela se desloca. Cada botão por baixo do PTT liga e desliga
a sua secção sozinho, quantas quiser ao mesmo tempo.

O Def#2 é o predefinido numa instalação nova. O **Def#2** e o **Def#3**
dividem a zona por baixo da cascata em duas partes:

* **Em cima a fila de painéis 1, as visualizações:** Sinc. farol, Detalhe, Farol MM e Gráfico do S-meter. De fábrica só se vê uma de cada vez. Um clique noutro botão muda a visualização, um segundo clique no mesmo fecha-a. As quatro têm então a mesma altura, por isso nada salta ao mudar. Sem a marca em **Fila de painéis 1: Só um painel de cada vez**, várias visualizações ficam umas por baixo das outras, cada uma com a altura de que o seu conteúdo precisa.
* **Por baixo a fila de painéis 2, os comandos:** ALT-Modem, Áudio, Bandscope, CW Decoder, Receção, FreeDV, HamDRM, Memory, Recording,
  Transmissão, Transcription, Tune, User-Btn e Voice-Keyer, quantos quiser ao mesmo tempo (ou só um, ver
  **Só um painel de cada vez** no capítulo 10). Esta parte
  preenche o resto da janela e desloca-se sozinha. A sua barra de botões fica
  parada. Cada secção tem só a altura de que o seu conteúdo precisa.

No Def#2 e no Def#3 os botões não ficam por baixo do PTT, mas como barra logo por
cima da sua parte. Assim a cascata e
a visualização ficam paradas enquanto
percorre os comandos.

Se a janela for baixa demais para isso, cresce sozinha. Ao abrir em cima uma
vista, o StyXmtr estica a janela para baixo até caberem a vista, a barra de
botões da fila de painéis 2 e uma parte dos comandos por baixo. Ao abrir em
baixo uma área, a janela fica alta o suficiente para a mostrar inteira. Nunca
ocupa mais do que a altura do ecrã e não volta a encolher quando fecha algo.
Maximizada ou em ecrã inteiro, o tamanho fica como está.


## 5. Receber

### 5.1 A cascata grande

A curva de cima mostra o espetro, e por baixo corre a cascata.

Um clique sintoniza essa frequência, e a linha vermelha mostra a frequência
de receção. A roda do rato move o VFO um passo. Também funciona com Magic
Mouse e trackpad: um entalhe, um passo.

Também pode **arrastar** a linha vermelha. Sobre ela, o ponteiro transforma-se
numa seta dupla horizontal. Mantenha premido o botão esquerdo do rato e a linha
segue o ponteiro até o soltar, e o áudio também. A frequência ajusta-se ao passo
de sintonia, ou seja, ao dígito sublinhado do mostrador grande de frequência. Sem
zoom, cada píxel abrange algumas centenas de hertz. Para os últimos hertz, amplie
com o zoom ou use a roda do rato.

No modo CENT não é possível arrastar a linha, porque aí a imagem move-se com o
VFO. Também fica fixa durante a emissão e em RADE. Se uma emissão começar enquanto
arrasta, o VFO fica onde está nesse momento.

Por cima da cascata, uma faixa mostra os spots DX do farol multimédia e as
suas teclas de memória ocupadas, cada um por cima da sua frequência. De cada
etiqueta desce uma linha tracejada vertical até à cascata, também da marca
*FreeDV* (secção 7.6). Quantas
linhas tem esta faixa define-se em *Definições > Aparência*.

Por baixo da cascata, uma faixa colorida mostra o **plano de banda**: no
QO-100 o do transponder de banda estreita, em 2 m, 70 cm, 23 cm e 13 cm o
plano de banda do DARC para a Região 1 da IARU. Mostra onde ficam CW, SSB,
digitais, faróis, FM, repetidores e satélites.

**Mode Follow Bandplan**, em *Definições > Aparência*, ajusta o modo segundo o plano de banda.
De fábrica está desligado. Se o marcar, o StyXmtr muda de modo assim que o VFO pára
noutro segmento:

| Segmento | Modo |
|---|---|
| CW e faróis | CW |
| Digital no QO-100, MGM nos 2 m | USB-D |
| SSB | USB |
| FM e repetidores, e ainda DIGI nos 2 m (packet radio e APRS) | N-FM |
| MIX, SAT, ATV, DATV, LINK/DV, no QO-100 o farol central e o superior | fica como está |

Se depois escolher outro modo à mão, vale até ao segmento seguinte. Fica também o que já
serve, por exemplo CW-R no segmento CW ou RADE V2 no digital. Os botões de memória, os
recetores de memória e as etiquetas de frequência trazem o seu próprio modo, que tem
prioridade. O mesmo vale para o WSJT-X e outros programas que sintonizam por rigctld ou
TCI num modo de dados. Enquanto transmite, nada muda. Nas bandas sem a faixa do plano de
banda, como as ondas curtas, a opção não faz nada.

Por cima da cascata aparecem ainda marcas verdes, as marcas de frequência.
De origem são cinco no QO-100: **WSJT-X** em 10489,540 MHz, **FreeDV** em
10489,640 MHz, **HamDRM** em 10489,630 MHz, **BC** para Broadcast em
10489,855 MHz e **EM** para Emergency, ou seja, emergências, em 10489,860 MHz.
Ao passar o rato por cima, o StyXmtr mostra a frequência e a descrição. Um
clique sintoniza lá e define também modo, filtro e NR. De origem, WSJT-X e HamDRM
passam para USB-D, FreeDV para RADE V2, BC e EM para USB com FIL 1 e NR OM-LSA. Em *Definições > Marcas de freq.* escolhe que marcas se
veem e acrescenta as suas (secção 10).

Com o farol sincronizado, o StyXmtr não transmite em ponto nenhum entre
10489,745 e 10489,755 MHz. Essa faixa pertence ao farol central. Se sintonizar
lá e premir o PTT, o StyXmtr recusa e indica o motivo na barra de estado.
Antes da sincronização só o próprio farol fica vedado.

A cascata mantém-se escura também no tema claro. Sobre fundo claro, os sinais
fracos desaparecem.

### 5.2 Trecho e cores

Por baixo da cascata define o que ela mostra. No **modo FIX** mostra um
trecho fixo, que escolhe com *Edge 1* a *Edge 7*. Numa banda direta, FIX
mostra toda a janela que o Pluto está a amostrar. No **modo CENT** o trecho
acompanha o VFO. A sua largura escolhe-se em *Span*, de ±2,5 kHz a ±1 MHz. Só se oferece o que a **taxa de
amostragem** permite: até ±250 kHz a 0,768 MS/s, ±500 kHz a 1,344 MS/s,
±750 kHz a 2,304 MS/s e ±1 MHz a 3,072 MS/s. Se baixar a taxa, o StyXmtr usa o
trecho mais largo que ainda cabe e volta à sua escolha com a taxa mais alta.

No modo FIX também pode **ampliar** na lista *Modo*: *FIX x2* a *FIX x16*
ligam o FIX com esse nível de zoom, *FIX (fixed edges)* sozinho corresponde a
1x. Só se oferecem os níveis que deixam uma vista de pelo menos 5 kHz. O Bandscope mostra então só uma parte do trecho fixo, com *4x* um
quarto. Em baixo no Bandscope, logo acima do plano de banda, aparece uma barra
horizontal. O seu cursor indica que parte está a ver. Arraste-o, clique ao lado
ou rode a roda do rato sobre a barra, e a vista desloca-se. Um duplo clique na
barra traz a vista de volta ao VFO. Enquanto arrasta o cursor, o StyXmtr
calcula a imagem de forma grosseira (*coarse*) para que acompanhe mais depressa.
Ao soltar, volta a valer a sua resolução. Num novo nível de zoom a cascata recomeça do início.

Em CENT e com zoom, o Bandscope mostra também o filtro de receção, tal como a
vista de detalhe: uma área clara com duas bordas vermelhas tracejadas. Em FIX 1x
vê-se só a linha do VFO, porque o filtro teria apenas alguns píxeis de largura.

![Zoom 8x em QO-100. A barra em baixo no Bandscope mostra onde está a vista. O VFO fica fora, à direita, e a seta no bordo aponta para ele.](images/pt/main_zoom.png)

A roda do rato sobre o Bandscope continua a sintonizar o VFO. O VFO pode sair
da vista, e a vista não o acompanha. Uma seta no bordo esquerdo ou direito
indica então de que lado está o VFO. Para sintonizar uma frequência da vista,
clique nela como de costume.

Com os botões do VFO *VFO A*, *VFO B*, *A = B*, *B = A* e *A ⇄ B* é diferente:
saltam para outra frequência. Se esta ficar fora da vista, a vista salta junto
e põe o VFO ao centro, tanto quanto os bordos permitem. Se ficar dentro da
vista, a vista fica onde está. As teclas de memória *M1*, *M2* e assim por
diante fazem o mesmo, também quando as chama por MIDI ou rigctld.

Com o zoom a resolução também fica mais fina. O StyXmtr calcula de novo o
espetro para a vista, e com *16x* os pontos de frequência ficam dezasseis vezes
mais juntos. Assim separa sinais que sem zoom se fundem num só traço. Como cada
ponto abrange menos largura de banda, também apanha menos ruído, cerca de 12 dB
a menos com *16x*. O StyXmtr compensa isso: o ruído fica à mesma altura quando
amplia, e a escala S desloca-se com ele. Um sinal continua a marcar o seu valor
S e destaca-se mais claramente do ruído. O *Nível ref.* mantém o seu ajuste.

**Nível ref.** e **Amplitude** controlam as cores. O nível de referência
define a partir de onde a imagem clareia, a amplitude quantos dB abrange a
escala de cores. Funciona como o brilho e o contraste de um monitor.

A **linha S9** do espectro pode ser agarrada com o rato. Sobre ela o
ponteiro passa a uma seta dupla vertical. Arraste a linha para cima e a
visualização expande-se: o bordo inferior com o ruído fica onde está e a zona
entre o ruído e S9 ganha altura. Arrastada para baixo, volta a comprimir-se.
O StyXmtr ajusta o nível ref. e a amplitude para que S9 fique sob o ponteiro,
e os dois controlos acompanham. Com Shift premido apenas desloca a escala; a
amplitude mantém-se. Um duplo clique na linha repõe ambos em 0 dB e 60 dB. Um
clique na linha não sintoniza. Quando um dos controlos chega ao limite, a
linha para. O nível ref. vai de −20 a +40 dB, para cima tanto como em Detalhe, por isso a partir do ajuste
inicial S9 pode ser levado até ao bordo superior. A linha só existe com a unidade S, dBm ou dBµV e uma referência
para S9 (ver *Unit* em 5.3). Com dBm e dBµV é a linha amarela em −93 dBm ou
14 dBµV. A amplitude ajusta-se em passos de 1 dB.

### 5.3 Secção Bandscope

![A secção Bandscope.](images/pt/rig_scope.png)

Cada lista põe o seu nome antes do valor, por exemplo *Resolution coarse*. As listas estão em três grupos. Em **Bandscope** está o que vale para o espetro e a cascata ao mesmo tempo (*Window* e *Colors*). Em **Cascata** estão *Speed* e *Levels*. **Espetro** tem três colunas: *Resolution* e *Smoothing*, ao lado *Peak*, *Peak label* e *Unit*, e à direita *Max hold* com a sua caixa por baixo.

**Resolution** (resolução) vai de *coarse* a *very fine*. Mais fina separa melhor sinais
próximos, mas exige mais cálculo. **Speed** define a velocidade da cascata
(*fast*, *medium*, *slow*).

**Levels** decide como a cascata distribui as cores. Com *Auto* encontra-as sozinha: o ruído fica na parte de baixo e escura da escala de cores e mantém as suas gradações finas, os sinais ficam claros. Com *Ref/Range* usa o nível de referência e a amplitude como o espetro, tal como o SDR#. Esses dois controlos passam então a ajustar também a cascata. *Levels* vale da mesma forma para as cascatas de *Detail*, em torno do VFO e do áudio. Com *Ref/Range* seguem aí os próprios controlos de nível de referência e amplitude da vista Detail.

**Window** escolhe a função de janela para o cálculo do espetro: Hann,
Blackman-Harris, Youssef-Touil ou Kaiser-Bessel. Pense nelas como lentes
diferentes. Uma mostra os sinais com mais nitidez, outra faz com que os sinais
fortes se espalhem menos sobre os vizinhos. Hann serve quase sempre.

**Colors** escolhe o esquema de cores para todos os ecrãs de uma vez:
Bandscope, Detalhe, BF, baliza MM e S-Plot. *StyXmtr Def#1*, *StyXmtr Def#2* e *StyXmtr Def#3* vão do azul-noite ao
turquesa e ao amarelo, quase até ao branco, com a curva amarela. Só diferem na
área sob a curva do espetro: o Def#1 desenha só a linha, o Def#2 preenche-a de
forma uniforme e o Def#3 com gradiente. De fábrica está o Def#1. *Spectravue* vem do programa SDR com o mesmo nome e vai do preto ao azul, turquesa e verde, até ao amarelo, vermelho e rosa; também aqui as curvas ficam laranja. Ao mudar, também é recolorido o que já está
na cascata.

Além disso, o StyXmtr traz dez esquemas de cores como ficheiros: as paletas de
cascata que Alexandru Csete reuniu para o SatNOGS (Black-white, Blue-white,
Current, Glow, Linrad, Nature, RGB1, RGB2 e SDR#) e *WebSDR*, com as cores das páginas WebSDR, do preto ao azul, violeta e laranja, até ao amarelo e branco. No primeiro arranque o StyXmtr cria-os na pasta dos esquemas
próprios. Aí altera-os, muda-lhes o nome ou apaga-os como os seus. O que apagar
não volta. Se um dos seus esquemas já tiver o mesmo nome, o seu fica intacto.

Cada esquema de cores define também como o StyXmtr desenha a área sob a curva
do espetro. Num esquema próprio escolhe isso em *Definições > Esquemas de
cores*, em **Área**, e guarda com *Guardar*, como as cores. *Gradiente*
desenha na cor da curva, intenso no nível de ruído, pálido em direção à margem
inferior. O StyXmtr Def#3 e o Spectravue também desenham assim. *Uniforme* preenche a
área com a mesma intensidade em todo o lado. *Só linha* omite a área e desenha
apenas a curva. Vale para o bandscope e para a vista de detalhe. Se quiser um
esquema integrado com outra área, crie uma cópia com *Novo*. No ficheiro do
esquema a escolha fica como `"fill"` com `gradient`, `solid` ou `line`. Se o
campo faltar, como num esquema do SDR++, vale o gradiente.

**Peak** marca os 3, 5 ou 7 sinais mais fortes. Em **Peak label**
escolhe o que as marcas mostram: um símbolo, o nível ou a frequência.
**Unit** põe a escala em S, dBm ou dBµV. No QO-100 isso só funciona com o
farol sincronizado, porque é ele que dá a referência para S9. Em 2 m, 70 cm,
23 cm e 13 cm vale S9 = −93 dBm, e aí a unidade pode ser sempre escolhida.

**Max hold** (retenção de picos) funciona como no IC-7300: para cada frequência, o
espetro guarda o nível mais alto como uma linha branca fina por cima da curva.
Assim vê também um sinal que só aparece por um instante. Pode escolher
*Off*, *3 s*, *10 s*, *30 s* ou *Permanent*. Quando o tempo de
retenção acaba, a linha salta nesse ponto para o nível atual; com
*Permanent* fica. Se escolher o valor de novo, a linha recomeça. O mesmo
acontece quando muda o trecho, *Nível ref.* ou *Amplitude*.

Por baixo está a caixa **Retenção suavizada**. Sem a marca, o Max hold guarda
os picos das imagens não suavizadas. Assim fica também um sinal breve que a
suavização tiraria da curva, por isso a linha fica muitas vezes bem acima da
curva. Com a marca, o Max hold usa a suavização de *Smoothing* e a
linha fica perto da curva. De fábrica a caixa está desmarcada; sem Max hold
fica bloqueada.

**Smoothing** suaviza a curva do espetro em quatro níveis: *Off*, *low*,
*medium* e *high*. Mistura cada imagem com as anteriores: o ruído de fundo
acalma, e mesmo assim um sinal novo aparece de imediato. Atua só na curva, não
na cascata, mas em todos os espetros, também no da vista Detalhe. No
bandscope grande cada nível atua igual em qualquer taxa de amostragem. Entrega
sempre o mesmo número de imagens por segundo; a 1,344 MS/s cada imagem faz a
média de mais FFT. Por isso a cascata também corre à mesma velocidade em
qualquer taxa. A altura da
cascata ajusta-se em *Definições > Aparência*.

### 5.4 Secção Detalhe

A vista de detalhe tem duas metades, uma espécie de lupa. À esquerda vê a
vizinhança do VFO, alguns kHz para cada lado. À direita vê o próprio áudio de
receção, ou seja, o que sai do altifalante. Cada metade mostra espetro e
cascata, e a da direita pode mostrar também a forma de onda. Por baixo
escolhe o que ver (*All*, *Spectrum*, *Waterfall*, *Spectrogram*, *Waveform*), além do
span, do nível de referência e da amplitude. Um clique na metade esquerda
sintoniza o VFO nesse ponto. Também pode arrastar a linha vermelha do VFO ao
centro, como na cascata grande (5.1) e com o mesmo passo de sintonia. A imagem
fica parada e a linha atravessa-a com o filtro. Entretanto, uma das margens pode
ficar vazia. Quando soltar, o VFO volta a estar ao centro.

Como na cascata grande, uma linha vermelha à esquerda marca a frequência de
receção. Duas linhas vermelhas tracejadas marcam o início e o fim do filtro
escolhido (FIL 0 a FIL 3), e a zona entre elas aparece ligeiramente clareada.
A cascata grande mostra só a linha do VFO.

Com a metade direita em *Spectrum*, uma linha tracejada da cor das linhas verticais do bandscope marca
1 kHz. Assim avalia a altura do tom num relance, por exemplo ao sintonizar
uma baliza. As outras vistas não mostram a linha.

Se puser o span pequeno, a imagem fica mais fina. O StyXmtr calcula então só
a parte que vê e amostra-a com mais densidade, até quatro vezes mais fina do
que o normal (cerca de 3 Hz em vez de 11,7 Hz por ponto). Assim separa dois
tons a poucos hertz de distância. Em troca a imagem reage um pouco mais
devagar; no nível mais fino uma linha cobre cerca de 0,3 s. Um tom fica também
mais alto acima do ruído, porque o ruído se reparte por mais pontos.

Em WFM a metade esquerda mostra toda a emissora de radiodifusão, até
±100 kHz à volta do VFO. A direita vai até 20 kHz, assim vê também o tom
piloto nos 19 kHz. O StyXmtr guarda valores de span próprios para WFM, os
outros modos mantêm os seus.

A metade direita oferece ainda *Spectrogram*. Mostra então o áudio de receção
como espetrograma: a frequência na vertical, 0 Hz em baixo e o span em cima.
O tempo corre na horizontal; a coluna mais recente fica à esquerda e desloca-se
para a direita. À esquerda lê a frequência, em baixo os segundos. Um
assobio contínuo aparece como uma linha horizontal.

Também *Waveform* corre da esquerda para a direita: o mais recente fica à
esquerda e o eixo de baixo conta para trás a partir de 0 em milissegundos.

### 5.5 Secção Receção

![A secção Receção.](images/pt/rig_rx.png)

A **HW AGC** é o controlo automático de ganho (CAG) dentro do Pluto. Escolhe *HW AGC Off*,
*HW AGC Slow* ou *HW AGC Fast*. Também **Filtro** e **NR** levam o nome no valor. Desligada, vale o **Ganho de RF** fixo de 0 a 70 dB.

A **DSP AGC** é o segundo controlo. Trabalha no computador, depois do filtro, e mantém o áudio com o
mesmo volume. A lista está por baixo do ganho de RF e, por baixo dela, o regulador **Ganho DSP**. Com *DSP AGC Auto*
o StyXmtr ajusta o ganho sozinho e o regulador mostra o que está a usar. Se escolher
*DSP AGC Off*, passa a valer o ganho fixo que definir no regulador, de -20 a 60 dB. O
StyXmtr começa com o último valor do controlo, por isso o áudio não dá saltos. Com Off, os sinais
fortes continuam fortes e os fracos, fracos. Se chegar muito mais nível, o StyXmtr limita o áudio,
que soa distorcido. Baixe então o ganho. Em FM, WFM, RADE e RADE V2 não há nada a escolher e a lista
está a cinzento. Os recetores Memory regulam sempre o nível sozinhos. O StyXmtr memoriza a definição
para cada rádio.

**Filtro** escolhe uma de quatro larguras de filtro por modo (FIL 0 a
FIL 3). Com **Largura filtro** ajusta o filtro escolhido: em SSB e CW de 100
a 3500 Hz, em AM e FM de 2 a 20 kHz.

**NR** liga a redução de ruído. O método chama-se OM-LSA. Aprende como soa o
ruído constante e retira-o, um pouco como o seu ouvido deixa de notar o
zumbido de uma ventoinha ao fim de algum tempo. **NR nível** define a força
com que atua. Em RADE e nos modos de dados fica desligada, porque aí
falsearia o sinal.

**ANT RX** fica na barra lateral por cima de Band e só aparece se o seu
Pluto oferecer duas entradas de receção. Para
isso o firmware tem de estar no modo `2r2t` (`fw_setenv mode 2r2t` e
reiniciar); um Pluto Plus vem muitas vezes assim de fábrica. Escolhe
*ANT RX1* ou *ANT RX2*. O StyXmtr guarda a escolha para cada banda. Com o LNB
em RX1 e a antena de 2 m em RX2, a receção muda sozinha quando troca de banda.
Pela rede passa sempre uma só entrada, por isso a quantidade de dados não
muda. Cada troca perde cerca de 20 ms de receção. O transmissor escolhe-se
à parte, com ANT TX ao lado (ponto 7.2). ANT RX só aparece com o modo 2R2T ligado (*Definições > Rádio*, capítulo 10).

**Auto notch** (na barra lateral) procura assobios, como uma portadora a meio de uma
conversa, e corta-os por si.

**Desvio FM** aplica-se à receção e à emissão em N-FM. Escolha *±2,5 kHz*
para a canalização de 12,5 kHz prevista no plano de banda do DARC, ou
*±5 kHz* para equipamentos com canalização de 25 kHz. Se uma estação soar
distorcida ou muito baixa, muitas vezes o desvio não coincide.

### 5.6 Secção S-Plot

O gráfico mostra a intensidade do sinal dos últimos 1, 5, 15 ou 60 minutos, um
valor por segundo. Assim vê, por exemplo, se uma estação está a enfraquecer
lentamente. A unidade escolhe-se como na cascata (S, dBm, dBµV), e há ainda
*S/N* e *Beacon S/N*. À direita ficam o valor atual e o máximo, a média e o mínimo do
período. Para S, dBm e dBµV o gráfico precisa do farol sincronizado como
referência. A curva e a área têm o aspeto do espetro do Bandscope, no esquema de
cores escolhido lá em *Colors*.

**S/N** mostra o histórico da S/R que também aparece nos instrumentos
(secção 4.2): quanto o sinal no VFO se destaca do ruído, em dB. Não precisa de
um farol sincronizado.

Por baixo da unidade está **Suavizar**. Se o marcar, a curva acalma, porque cada
ponto mostra então a média dos últimos segundos. Quantos depende do período:
5 s com 1 min, 10 s com 5 min, 30 s com 15 min e 60 s com 60 min. A margem
direita continua a ser o presente. Os valores à direita do gráfico não são
suavizados, por isso continua a ver ali os picos e quebras reais.

**Beacon S/N** ajuda a apontar a parabólica. A intensidade do sinal não serve
para isso, porque o farol é a referência de S9: com o VFO sobre ele, o gráfico
mostra sempre cerca de S9. Com *Beacon S/N* vê antes, em dB, quanto o farol se
destaca do ruído ao lado. Aí entra o ruído do LNB e do transponder, e não
precisa de calibração. O farol também não tem de estar sincronizado. Basta que
o StyXmtr o tenha encontrado; até lá aparece um traço. O título indica o farol
medido. De fábrica é o central.

Rode a parabólica em pequenos passos e espere cerca de um segundo depois de
cada um, que é o ritmo a que chega um valor novo. Só conta se a curva sobe ou
desce. O número em si é mais alto do que a S/R dos instrumentos
(secção 4.2), porque o
StyXmtr mede uma fatia muito estreita à volta do farol. Os valores de faróis
diferentes não se podem comparar. O StyXmtr regista todas
as unidades ao mesmo tempo. Se mudar a unidade, o histórico aparece logo.

### 5.7 Volume e squelch

**Volume** (na barra lateral *AF*) vai de 0 a 200 %. Em USB-D, LSB-D, CW-D e CW-R-D o regulador pára nos 100 %, porque acima disso o limitador misturaria os sinais de dados entre si. RADE e RADE2 vão até 200 %, porque aí o limitador só recebe a voz já descodificada. O **Squelch** mantém o altifalante calado
enquanto só chega ruído. À esquerda está a lista e à sua direita o
**limiar**:

* **SQL-Off**: o squelch está desligado e ouve tudo.
* **SQL-Level**: abre assim que o sinal passa o limiar.
* **SQL-Level&Voice**: só abre quando o sinal passa o limiar e alguém fala. Uma portadora ou
  o ruído ficam mudos.

Enquanto o squelch está ligado, a lista aparece realçada a cor. O limiar vai de
0 a 100 % e define quão nítido o sinal tem de ser. Atua com SQL-Level e com SQL-Level&Voice.
Com SQL-Level&Voice, 0 % significa que só a deteção de voz decide.

### 5.8 Secção Transcription

O Transcription escreve o que é dito e mostra-o numa janela própria. Se quiser,
por baixo de cada linha aparece a tradução para alemão ou inglês. Assim pode
acompanhar um QSO em francês ou italiano sem saber a língua.

**Nota:** o Transcription é experimental. O texto pode estar errado, sobretudo
com sinais fracos e com indicativos. A tradução é feita por uma máquina, que às
vezes falha o sentido. Conte também com que o comportamento e os comandos mudem
em próximas versões.

A função foi pensada para o QO-100. Existe nos dois layouts, mas não no
Raspberry Pi. Aí falta poder de cálculo: mesmo o modelo pequeno mal acompanha
e o Pi abranda por causa do calor. Por isso, no Pi a secção mostra só um
aviso. Em cima, a secção
tem a tecla e três escolhas:

* **Transcription** liga o reconhecimento e abre a janela. Um segundo clique
  desliga ambos, tal como fechar a janela.
* **Modelo**: o *Turbo* reconhece melhor, também dialetos. O *Small* é mais
  pequeno e calcula mais depressa, mas erra mais. De fábrica vem o Turbo.
* **Idioma**: deixe aqui *Auto*. Assim o StyXmtr reconhece em cada passagem
  que idioma se fala. Se fixar um idioma e chegar outro, o modelo traduz às
  escondidas, e mal.
* **Traduzir**: *Off*, *German* ou *English*. Se o texto já estiver no idioma
  de destino, não há tradução.

Por baixo seguem o botão **Save text** e a caixa **Own TX** (ver abaixo). Com Save text ligado, o StyXmtr escreve cada linha
de imediato num ficheiro de texto na pasta das gravações. Tem o nome de uma
gravação, mas termina em `.txt`, por exemplo
`20261213_092600UTC_10489850kHz.txt`. Ao lado, a secção diz o que está a
acontecer: *A carregar o modelo …*, depois por exemplo
*em curso · 0,65 × tempo real · Idioma: German*. O número diz quanto tempo o
StyXmtr precisa para um segundo de som. Se passar de 1 ou a linha disser
*não acompanha*, escolha o Small.

![A janela Transcrição. Por baixo de cada linha está a tradução, os indicativos estão a negrito.](images/pt/transcription.png)

**A janela** mostra uma linha por passagem: hora em UTC, frequência em kHz, o
idioma reconhecido e o texto. A linha mais recente fica em baixo. Os indicativos
ficam a negrito, mesmo quando soletrados: «Delta Lima One Echo Golf Lima» passa
a DL1EGL. Os locators também: «Juliet Oscar 31 India Echo» passa a JO31IE. A tradução fica na linha de baixo, um pouco mais clara. Se mudar a
frequência mais de 1 kHz, um traço com a nova frequência separa as linhas.
**Copy** copia tudo como texto para a área de transferência, **Clear** esvazia
a janela.

De fábrica o StyXmtr não transcreve a sua própria emissão. Enquanto o PTT está
premido, o reconhecimento descansa. Mas no QO-100 ouve-se a si próprio de
volta do satélite. Marque **Own TX** e o StyXmtr transcreve também a sua
passagem, tal como volta do satélite. Essas linhas levam *TX* antes da língua,
por exemplo *TX PT*. Assim vê se o entendem bem. Nas outras bandas nada volta
enquanto transmite, aí a tecla não tem efeito.

**Descarregar os modelos.** Os modelos são grandes demais para o instalador. Por
isso, da primeira vez que liga, a secção pergunta antes. Diz quantos MB faltam,
de onde vêm e para que pasta vão. Com **Download** o StyXmtr descarrega-os, uma
barra mostra o progresso e **Cancel** interrompe. Depois abre-se a janela. Da
primeira vez que escolher uma tradução, a secção pergunta da mesma forma. Os
tamanhos:

| O quê | Tamanho | Origem |
|---|---|---|
| Modelo Turbo | 575 MB | huggingface.co |
| Modelo Small | 191 MB | huggingface.co |
| Tradução para alemão | 717 MB | github.com |
| Tradução para inglês | 753 MB | github.com |

Depois, os modelos ficam na pasta `StyXmtr/Modelle` da sua pasta pessoal. O
StyXmtr verifica cada ficheiro com uma soma de controlo antes de o usar. A
descarga é a única vez que o Transcription vai à internet. O reconhecimento e a
tradução são calculados pelo seu próprio computador, e nada disso sai dele.

O StyXmtr traduz de alemão, inglês, francês, italiano, espanhol e neerlandês.
Para alemão, o neerlandês passa pelo inglês, o que custa alguma precisão. O
Transcription reconhece mais idiomas do que traduz. Uma linha noutro idioma
fica então sem tradução, e a linha de estado diz porquê.


### 5.9 Secção CW Decoder

O CW Decoder escreve como texto o CW recebido. Trabalha no seu computador e não precisa
de Internet, nem de um segundo programa, nem de um cabo virtual. Também não há nada para
descarregar: o modelo de reconhecimento já vem dentro do StyXmtr.

**Nota:** o CW Decoder é experimental. O texto pode estar errado, sobretudo com sinais
fracos e manipulação manual irregular. Confirme um indicativo de ouvido antes de o
escrever no log.

![A secção CW Decoder. Os indicativos estão a negrito, o texto cinzento no fim ainda pode mudar.](images/pt/cw_decoder.png)

É assim que se usa:

1. Escolha CW, CW-R, CW-D ou CW-R-D. Noutros modos o descodificador não lê, e a secção
   indica-o.
2. Abra a secção com o botão **CW Decoder** e clique lá dentro na tecla **CW Decoder**.
   Um segundo clique desliga-o. Depois de cada arranque do StyXmtr está desligado.
3. Sintonize a estação como costuma ouvir CW. Não é preciso acertar exatamente no tom.
   O descodificador procura-o sozinho e segue-o se ele se deslocar devagar.

Ao lado da tecla vê-se o que está a acontecer:

| Indicação | Significado |
|---|---|
| *procura um tom* | Está a funcionar, mas não ouve manipulação. |
| *tom em 612 Hz* | É a estação que está a ler. |
| *em pausa, emissão própria* | Está a emitir, entretanto ele descansa. |
| *3 s perdidos, o computador não acompanha* | O computador está sobrecarregado, falta um pedaço de texto. |

**O texto** aparece diretamente na secção, precedido da hora em UTC e da frequência em
kHz. A linha mais recente fica em baixo. O que parece um indicativo está a
negrito. O fim da linha em curso é cinzento, porque ainda pode mudar. Ao fim de dois a
três segundos fica definitivo. Uma nova linha começa após uma pausa, com outra estação,
depois da sua própria emissão e quando muda a frequência mais de 50 Hz. O StyXmtr
divide as passagens muito longas após 300 caracteres. Se subir na lista, ela fica aí.
Volta a acompanhar assim que estiver de novo no fundo. **Copy** põe tudo como
texto na área de transferência, **Clear** esvazia a lista. O StyXmtr guarda as últimas
500 linhas, mas só até o fechar.

Se fechar a secção, o descodificador continua a ler em segundo plano. Encontra o texto
quando a voltar a abrir. Para o desligar, clique na tecla **CW Decoder** dentro da
secção.

**Várias estações no filtro.** O descodificador lê só uma de cada vez. Escolhe o tom
manipulado mais forte e prefere os tons próximos do seu tom de CW, 600 Hz de fábrica.
Ignora uma portadora contínua. Se ler a estação errada, sintonize a que quer no seu tom
de CW ou escolha um filtro mais estreito.

**O que sabe e o que não sabe.** Conhece as letras de A a Z, os algarismos e o ponto, a
vírgula, a barra e o ponto de interrogação. Não conhece tremas nem sinais de serviço
como SK. Nos nossos ensaios com sinais gerados de 16 a 30 WPM leu quase sem erros até
cerca de 8 dB abaixo do ruído, medido em 2,5 kHz de largura de banda. A 12 dB abaixo do
ruído já um em cada quatro caracteres estava errado. Com manipulação manual e numa banda
cheia, conte com mais erros. Muitas vezes os caracteres estão certos, mas os espaços
entre palavras não.

O descodificador não escreve a sua própria emissão. Recomeça um segundo depois de largar
o PTT, para que no QO-100 também o seu eco do satélite não entre no texto. Lê sempre a
receção principal, mesmo enquanto ouve um recetor de memória.


## 6. VFO, bandas e memórias

### 6.1 A indicação de frequência

A indicação grande mostra a frequência de receção. À frente aparece qual VFO está ativo, **VFO A** ou **VFO B**. Com o Split ligado, a seguir aparece **RX**: o VFO mostrado recebe e o outro emite. Assim que emite em Split, a indicação passa para o VFO que emite e mostra a sua frequência com **TX**. Enquanto isso, não pode ser sintonizada. Com a roda do rato sobre um
algarismo sintoniza exatamente essa posição. Um clique num algarismo faz da
sua posição o passo de sintonia para a roda do rato na cascata, e ele fica
sublinhado. A indicação conta em kHz e escreve a unidade a seguir aos algarismos. Os três algarismos depois da vírgula são os hertz, e um espaço separa os grupos de três à frente: `10 489 750,000 kHz`. Por baixo vê em MHz em que frequência emite e, no QO-100, também o
uplink. Se houver um conversor TX introduzido, segue-se também a frequência em que o próprio Pluto emite. Nesta linha, também as casas decimais estão em grupos de três: `10 489,750 000 MHz`. O rodapé da janela também mostra a frequência em MHz, com seis casas decimais.

Um clique na metade superior de um algarismo sobe a frequência nessa
posição, um clique na metade inferior desce-a. A posição passa também a ser
o passo de sintonia.

Se mantiver o botão do rato premido sobre o mostrador, abre-se ao fim de
pouco menos de um segundo um teclado numérico. O campo já mostra a frequência
do VFO, marcada a azul. Se começar a escrever, o primeiro algarismo substitui
a frequência marcada. Para a alterar, clique no sítio que quer mudar ou vá lá
com as setas. Os algarismos novos entram no cursor, **⌫** apaga o algarismo
antes dele e Delete o que vem a seguir. **MHz**, **kHz** e **Hz** escolhem a
unidade, também antes do primeiro algarismo. O StyXmtr converte o número do
campo, por isso a frequência mantém-se. Só **Enter**, em baixo à direita, ou a
tecla Enter do computador a aplicam. Assim, 144,3 em **MHz** e **Enter**
sintoniza 144,300 MHz. A unidade escolhida aparece na tecla Enter, e o StyXmtr
lembra-a para a próxima vez, em conjunto com a unidade ao lado do campo de
frequência do grupo VFO. Ctrl+C põe o que está marcado na área de
transferência ou, se nada estiver marcado, toda a entrada. Ctrl+V insere no
cursor uma frequência da área de transferência; no Mac use Cmd+C e Cmd+V. Os
espaços não atrapalham, o ponto e a vírgula contam como separador decimal e,
se vier uma unidade a seguir, o StyXmtr escolhe-a também. Com o rato, use o
botão direito no campo: abre-se um menu com **Cortar**, **Copiar**, **Colar**
e **Selecionar tudo**. **C** apaga toda a entrada, e Esc ou **Cancelar** fecham o
teclado. Pode arrastar o teclado com o rato pela sua barra de título. Da
próxima vez abre de novo no centro. Se a frequência estiver fora do que o
StyXmtr consegue receber, o teclado fica aberto e avisa.

As setas também sintonizam. **Esquerda** e **direita** deslocam o sublinhado
uma posição, **cima** e **baixo** mudam a frequência exatamente nesse passo.
Funciona enquanto nenhum campo, controlo deslizante ou lista precisar das
teclas. Depois de Enter no campo da frequência ou de um clique num algarismo,
voltam a ser da indicação.

Se sintonizar em passos de 100 Hz ou mais finos, o StyXmtr mostra em cima à esquerda uma vista fina, à mesma altura e do mesmo
tamanho que os instrumentos à direita. Mostra a FI à volta do VFO, em cima como
espectro e em baixo como cascata, metade cada. A linha vermelha é o VFO, as linhas tracejadas são as margens do
filtro. O troço começa no VFO e abrange o filtro definido, de FIL0 a FIL3, até ao seu bordo exterior. Em USB mostra exatamente a banda de passagem acima do VFO, em LSB a de baixo, e em cima à esquerda lê-se então algo como «0 … +2,80 kHz». Se o filtro ficar dos dois lados do VFO, como em CW, AM ou FM, vai de bordo a bordo do filtro. Se escolher outro filtro, o troço adapta-se de imediato. O nível de referência, a amplitude e a divisão entre espetro e cascata ajustam-se em *Definições > Aparência > Vista fina*; de fábrica 0 dB, 60 dB e metade cada. Em WFM não há vista fina. Um clique na vista fina sintoniza ali com 10 Hz de precisão, e a
roda do rato por cima continua a sintonizar. Dez segundos depois do último
passo de sintonia desaparece sozinha. Não importa com o que sintoniza: roda
do rato sobre o bandscope, indicação grande de frequência, setas, um comando
MIDI ou a consola Logitech.

Em *Definições > Aparência* a vista fina tem um título próprio, **Vista fina**. Se não precisar dela, desmarque aí **Mostrar ao sintonizar**. De fábrica está marcada. Por baixo ajusta **Nível ref.** (−40 a +40 dB), **Amplitude** (20 a 120 dB) e **Divisão espetro | cascata** (15 a 85 %). Assim que mexe num dos três ajustes, o StyXmtr mostra a vista fina no bandscope, também sem a marca, e vê logo o efeito. Passados 10 s sem outra alteração, desaparece de novo. Para isso o Pluto tem de estar ligado. A marca e os três ajustes não pertencem a nenhum layout e podem ser mudados sempre, também num layout padrão.

**Linhas-guia para os modos digitais:** Aqui vê num relance se um sinal digital
está no sítio certo. Para isso, a vista fina mostra duas linhas tracejadas: é aí
que devem ficar as duas margens do sinal. A faixa colorida à volta de cada linha
mostra quanto ele pode estar desviado. Sintonize de forma que ambas as margens
fiquem nas suas faixas, e o descodificador consegue apanhar o sinal. Claro que
também tem de ser suficientemente forte.

O StyXmtr mostra só as linhas que interessam no momento:

* nos modos **RADE** e **RADE V2**, as desse modo,
* em USB-D e LSB-D, as de **HamDRM** ou **ALT-Modem** enquanto o respetivo
  painel estiver aberto. Com os dois abertos, vê as linhas de ambos.

| Modo | Sinal no áudio | Desvio permitido |
|---|---|---|
| RADE V1 | 720 a 2230 Hz | ±50 Hz |
| RADE V2 | 1040 a 1950 Hz | ±30 Hz, com *AFC* ±85 Hz |
| HamDRM | 350 a 2830 Hz | ±140 Hz |
| ALT-Modem | 290 a 2810 Hz | ±320 Hz |

A vista fina só mostra o que o filtro deixa passar. Com FIL 0, que o StyXmtr
define ao mudar para USB-D ou LSB-D, cabe tudo. Com um filtro mais estreito pode
faltar a linha superior.

Em HamDRM, oriente-se pela margem inferior. Está sempre quase no mesmo sítio,
enquanto um sinal mais estreito termina em cima até 350 Hz mais cedo.

### 6.2 VFO A e B, RIT e XIT

**VFO A** e **VFO B** alternam entre duas frequências. **A = B** copia A para
B, **B = A** o contrário, **A ⇄ B** troca os dois. Os VFO podem estar em
bandas diferentes. **Split** escuta num VFO e emite no outro.

**RIT** desloca só a receção, até ±2500 Hz em passos de 10 Hz. Com ele
recupera uma estação sem sair da sua frequência de emissão. No QO-100 é o
caso normal, porque o LNB da outra estação se desloca com a temperatura.
**XIT** desloca da mesma forma só a emissão. Um clique liga ou desliga RIT ou
XIT, um toque longo põe o desvio em 0 Hz.

### 6.3 Auto-VFO e Auto-RIT

Ambos existem em USB e LSB no QO-100.

**Auto-VFO** leva uma vez o VFO para a portadora da outra estação. Sintonize
aproximadamente um sinal de voz e prima o botão. O StyXmtr avalia de imediato
os últimos cinco segundos de receção e, se for preciso, escuta até mais 15
segundos. Quando o resultado é claro, o VFO salta e o emissor acompanha. Sem
resultado claro, o VFO fica onde está. A indicação diz então *ambíguo* ou
*sem voz*.

**Auto-RIT** liga o RIT e vai corrigindo o desvio enquanto a outra estação
fala. O emissor fica no VFO. Se levar o VFO para outra estação, o Auto-RIT
recomeça aí.

### 6.4 Secção Memory

As teclas de memória **M1**, **M2** e assim por diante guardam frequência, modo, filtro, NR e SQL. Uma tecla ocupada mostra a sua frequência, e a cascata mostra uma marca
com uma linha nesse ponto. Um clique numa tecla ocupada sintoniza lá e repõe filtro, NR e SQL como estavam ao guardar.

Para guardar, mantenha a tecla premida cerca de um segundo. Se já estiver ocupada, o
StyXmtr substitui-a. Um toque curto em **Clr** seguido de uma tecla apaga só essa tecla. Se
mantiver **Clr** premido cerca de um segundo, o StyXmtr apaga todas as
memórias. Com **+** e
**−** define quantas teclas existem, de 8 a 50.

#### Recetores Memory

Um recetor Memory permite-lhe acompanhar com os olhos e os ouvidos uma frequência enquanto o VFO está noutro sítio. Os oito recetores MR1 a MR8 ficam na coluna no bordo esquerdo da janela principal, sob o cabeçalho «Recetores Memory». Têm memória própria e nada têm a ver com as teclas de memória M1, M2 e assim por diante. Em **Definições > Aparência** pode pô-los também na coluna direita (secção 10, ordem das colunas).

![Dois recetores Memory: MR1 no farol CW inferior, MR2 no farol central. Neste momento ouve-se MR2, por isso o seu botão do altifalante está verde.](images/pt/memory_rx.png)

Para ocupar um recetor, sintonize o VFO e mantenha premido cerca de um segundo o botão **MR1** (até **MR8**) do recetor pretendido. O StyXmtr guarda nele a frequência, o modo, o filtro, o NR e o SQL e liga-o. O SQL guardado vale então também para o áudio deste recetor. O que lá estava guardado é substituído. De cima para baixo, cada recetor mostra:

- enquanto está ligado, um pequeno Bandscope: espetro e cascata ±3 kHz em torno da sua frequência, como a metade esquerda da secção Detalhe, com o filtro. Para isso o StyXmtr calcula um recetor próprio, e a receção principal não dá por nada. O nível de referência, a amplitude e a divisão ajustam-se para todos os recetores de uma vez em *Definições > Aparência > Recetores Memory*; os controlos do Bandscope grande não os alteram. As cores, a suavização e Levels vêm do Bandscope grande. O Bandscope tem sempre 85 píxeis de altura. Se nem todos os recetores couberem na janela, a coluna desliza com a janela.
- uma fila de três botões. Bem à esquerda, o botão largo **MR1**. Quando há uma frequência guardada, o botão mostra-a. Um clique desliga o recetor e volta a ligá-lo, e os seus dados ficam. Um toque longo guarda de novo o VFO. Deixe o rato sobre o botão para ver o modo, o filtro, o NR e o SQL. O botão do altifalante mantém o seu áudio, mais sobre isso em «Ouvir». À direita, **MR > VFO** sintoniza o VFO no recetor, e volta a ouvir a receção principal.

Se precisar de menos recetores, escolha um número menor em **Definições > Aparência**, em **Número de recetores Memory**. A coluna mostra então apenas de MR1 até esse número. Os recetores ocultos descansam, mas mantêm a frequência e as definições, e regressam assim que aumentar o número.

Cada recetor ligado custa alguma capacidade de cálculo, num PC Windows comum cerca de 3 % de um núcleo de CPU. Um desligado não custa nada, mesmo que ainda guarde uma frequência. Enquanto não ouvir um recetor, o StyXmtr só calcula para ele o valor S, a S/N e o Bandscope. O áudio com desmodulador e NR só o calcula quando estiver a ouvir ou o recetor tocar num cabo de áudio ou por TCI. Se o computador ficar apertado, desligue os recetores de que não precisa nesse momento.

A coluna desliza com o resto da janela principal através da sua barra de deslocamento; não tem uma própria. Um clique no cabeçalho «Recetores Memory» recolhe os recetores. Se precisar do espaço, recolha a coluna inteira com o botão **<** à esquerda por cima do Bandscope. Se os recetores estiverem à direita, é o botão à direita sobre o Bandscope. Em ambos os casos os recetores continuam a funcionar e volta a ouvir a receção principal. Com **>** expande a coluna de novo, tal como ao guardar um recetor por MIDI ou pela consola. Enquanto a coluna estiver expandida, a janela principal fica 297 píxeis mais larga, para que tudo o resto mantenha o espaço habitual.

**Ouvir:** Enquanto o ponteiro estiver sobre um recetor ligado, ouve-o em vez da receção principal, e o seu botão do altifalante fica verde. Afaste o rato e a receção principal volta. Com o botão do altifalante mantém o áudio, mesmo que o rato continue a andar. Um segundo clique liberta-o, e o botão do altifalante de outro recetor toma o lugar. Num ecrã tátil basta tocar no botão do altifalante. O volume e o AF Mute funcionam como na receção principal.

Nos modos de dados (USB-D, LSB-D, CW-D, CW-R-D) ouve sempre a receção principal. Assim o WSJT-X nunca recebe o áudio errado. Recording e Transcription também usam sempre a receção principal.

**Limites:** Um recetor só ouve o que o Pluto já recebe de qualquer forma. A 1,344 MS/s são cerca de ±537 kHz em torno do centro da gama de receção, a 0,768 MS/s cerca de ±307 kHz. Todo o transponder de banda estreita cabe lá dentro em ambos os casos. Se a frequência ficar de fora, por exemplo noutra banda, o Bandscope mostra «Offset do VFO demasiado grande». Quando o VFO volta, continua sozinho. Numa banda direta o recetor fica em pausa durante a transmissão, como a receção principal. WFM não existe no recetor Memory, e com RADE vê o sinal mas não ouve nada.

**Se aparecer «Offset do VFO demasiado grande»:** O rádio só recebe um pedaço da banda de cada vez, como uma janela pela qual se olha para a rua. Esta janela move-se com o VFO. Um recetor Memory, pelo contrário, fica na sua frequência. Se afastar demasiado o VFO, essa frequência já não está na janela e aparece a mensagem. Nada está avariado, e a frequência guardada mantém-se.

Até onde chega depende da taxa de amostragem:

| Taxa de amostragem | Largura da janela | Distância entre VFO e MR |
|---|---|---|
| 0,768 MS/s | 610 kHz | até 460 kHz |
| 1,344 MS/s | 1080 kHz | até 810 kHz |
| 2,304 MS/s | 1840 kHz | até 1380 kHz |
| 3,072 MS/s | 2460 kHz | até 1840 kHz |

Até esta distância o recetor Memory recebe de certeza, esteja acima ou abaixo do VFO. O StyXmtr coloca a janela de modo a caberem o VFO e o recetor Memory. Se estiverem ligados vários recetores Memory, têm de caber com o VFO numa única janela, senão um deles fica de fora. Durante a transmissão e durante uma gravação I/Q, o StyXmtr não move a janela só por causa de um recetor Memory.

Aproxime de novo o VFO da frequência do recetor Memory e ele continua sozinho. Se precisar sempre de mais distância, escolha uma **Taxa de amostragem** mais alta (capítulo 10). Um RTL-SDR chega no máximo a 2,304 MS/s.

**Um cabo de áudio próprio:** Cada recetor Memory pode também passar o seu áudio a outro programa, por exemplo a um segundo descodificador. Em **Definições > Aparência > Recetores Memory**, escolha em **Cabo de áudio virtual** um cabo virtual (por exemplo VB-Cable) para o MR1, o MR2 e assim por diante, e defina o mesmo cabo como entrada no outro programa. O recetor toca aí enquanto estiver ligado. O botão do altifalante, o volume e o AF Mute não mudam nada: o cabo recebe sempre o áudio completo. Também continua nos modos de dados. Dê a cada recetor o seu próprio cabo, senão os áudios misturam-se. Se o cabo escolhido faltar, o recetor fica aí em silêncio e não passa para o altifalante.

**Uma porta TCI própria:** Em vez de um cabo, um recetor Memory também pode usar TCI, por exemplo para um segundo WSJT-X ao lado da receção principal. Em **Definições > Aparência > Recetores Memory**, marque o recetor em **Servidor TCI**. De fábrica, o MR1 tem a porta 50011, o MR2 a 50012 e assim por diante até à 50018. No WSJT-X escolha *TCI Client RX1* como na receção principal, mas indique a porta deste recetor, por exemplo `127.0.0.1:50011`. Cada WSJT-X adicional precisa da sua própria instância (opção de arranque `--rig-name`).

O programa recebe o áudio e o S-meter deste recetor e pode sintonizá-lo: frequência, modo, largura do filtro, NR e squelch. O que ele define fica no recetor Memory e **substitui os valores guardados**. O VFO fica onde está. Por esta porta não se transmite, nem com TX Tune, e os dados I/Q só existem no servidor TCI em *Interfaces*. O recetor tem de ter uma frequência e estar ligado; caso contrário, a porta indica um rádio desligado. O botão do altifalante, o volume e o AF Mute não mudam o áudio. Se estiver baixo ou alto demais, use o **Nível RX** em *Interfaces*, que vale para todas as portas TCI.

O StyXmtr lembra-se dos oito recetores e volta a ligar no arranque seguinte os que estavam ligados. Tudo isto funciona também quando o Pluto está ligado ao Pi e o StyXmtr se liga pela rede. O áudio de cada recetor que está a ouvir ou que toca num cabo de áudio ou por TCI custa então cerca de 96 kB/s a mais.

### 6.5 Bandas

![Em 2 m não há farol. A escala usa S9 = −93 dBm segundo a IARU Região 1.](images/pt/main_2m.png)

A lista **Banda** salta para **QO-100** ou para 2 m, 70 cm, 23 cm e 13 cm. No
QO-100, o StyXmtr volta à última frequência usada aí.

Nas bandas diretas, a frequência mostrada é a frequência na antena, sem LNB e
sem transponder. A correção pelo farol fica parada aí. O Pluto tem uma mancha
espúria no meio da sua janela de receção, a chamada componente contínua, como
um grão de pó no centro da objetiva de uma câmara. Por isso o StyXmtr coloca a
janela de modo a que essa mancha não caia na sua frequência, e desloca-a assim
que sai pela margem.

Fora das bandas de amador, o StyXmtr só recebe. Aparece então *só receção*.

Os conversores e o LNB introduzem-se em *Definições > Rádio*
(capítulo 10).


## 7. Emitir

O botão PTT na barra lateral passa para emissão e volta atrás. A tecla **^**
à esquerda do 1 (num teclado alemão) faz o mesmo: um toque passa para
emissão, o seguinte volta à receção. Não escreve nenhum carácter. Funciona em
Windows e no Mac.

USB, LSB e RADE emitem-se em todo o lado onde a emissão for permitida. O
StyXmtr emite **CW** só nas bandas diretas, como portadora manipulada. O PTT
mantém-se 0,8 segundos depois de largar, para que nenhum relé bata entre dois
caracteres. No QO-100, em CW só existe a ajuda de sintonia. Também **AM** e
**N-FM** só funcionam nas bandas diretas, porque o transponder de banda
estreita permite no máximo 2,7 kHz de largura de banda. **WFM** é só de
receção.

Cada emissão termina o mais tardar com o temporizador PTT, de fábrica ao fim
de 5 minutos seguidos. Vale por igual para o botão, a tecla **^**, VOX, pedal,
MIDI e consola (secção 10). A barra **PTT** nos instrumentos mostra quanto
tempo resta (secção 4.2).

Mesmo assim, CW no QO-100 funciona com um programa de CW, nos modos **CW-D**
e **CW-R-D** (ponto 9.6). O StyXmtr emite então o tom do programa como em
USB-D.

**Simplex nas bandas diretas:** em 2 m, 70 cm, 23 cm e 13 cm, o recetor só
ouviria o seu próprio sinal durante a emissão. Por isso o StyXmtr silencia-o
por completo enquanto emite e para a cascata. Depois de largar, a receção fica muda ainda cerca de meio segundo, até o Pluto ter emitido tudo. Depois o áudio e a cascata continuam.

No QO-100 mantém-se o duplex, a não ser que o rádio esteja em *Simplex* (secção 3.1): ouve-se a si próprio através do satélite. Quão
baixo deve ficar esse retorno define-se com *Silenciar RX em TX*.

### 7.1 Secção Tune

Três títulos organizam a secção: *Potência de sintonia* por cima da potência
TX-Tune, *Sinais de teste* por cima dos botões de sinal e *Calibração do offset
TX do QO-100* por cima de **QTOC**. QTOC significa QO-100 TX Offset Calibration.
Este grupo só aparece quando a banda de 13 cm/3 cm está escolhida.

À esquerda, **Potência TX-Tune** define a potência, e ao lado vê logo
quantos dBm isso dá. À direita, os sinais estão em três colunas. Na primeira
está **Sine** (seno, 1000 Hz). A segunda coluna tem **Two-tone** (dois tons,
700 e 1900 Hz) e **Pulsed tone** (tom pulsado, 1000 Hz, 100 ms ligado, 400 ms
desligado), a terceira **Noise** (ruído, 0 a 3000 Hz) e **Speech noise**
(ruído de voz). Numa quarta coluna estão **QTOC** e **Apply offset**
para a calibração TX descrita mais abaixo.

O ruído é branco: até 3000 Hz todas as frequências têm a mesma força. O ruído
de voz tem o espectro médio de uma voz. Abaixo de 100 Hz e acima de 500 Hz cai
6 dB por oitava, por isso a 2500 Hz fica uns 12 dB abaixo dos 400 Hz. Os dois
têm o mesmo valor eficaz, com picos uns 12 dB acima. Carregam o amplificador
mais ou menos como uma voz comprimida, em média uns 9 dB menos do que o seno
com a mesma potência TX-Tune. Para medir a linearidade, o sinal de dois tons
continua a ser o indicado.

Como no QTOC, um sinal de teste só sai numa frequência livre. Depois do toque, o
StyXmtr escuta 2 segundos o canal que o sinal ocuparia: a largura do modo na
frequência de emissão, com 250 Hz de folga de cada lado. Se algum troço de
500 Hz ficar 2 dB ou mais acima do ruído, o StyXmtr não transmite e indica o
motivo por baixo das teclas. Caso contrário, o sinal sai. Se o StyXmtr já estiver
a transmitir, por exemplo com o PTT premido, não escuta. O segundo toque na
mesma tecla volta à receção, também durante a escuta. Se tocar noutra tecla enquanto transmite, muda só o sinal, por isso
sai sempre um só. A tecla tocada acende-se e por baixo das teclas corre o tempo restante:
ao fim de 90 segundos o StyXmtr volta sozinho à receção.

Se acionar o PTT durante o Tune, o Tune para de imediato. Tanto faz usar o
botão, a tecla **^**, o pedal, VOX, MIDI, a consola ou a tecla CW. Sai então
só o seu sinal, nunca os dois ao mesmo tempo. Isto vale também enquanto o
StyXmtr ainda escuta o canal antes do sinal de teste.

**PWR** e **Potência TX-Tune** usam a mesma escala: 100 % é a potência
máxima, 0 % são −37 dBm, logo acima do limiar a partir do qual o Pluto emite.
Pelo meio, as percentagens distribuem-se de forma uniforme em dB. Se a
potência máxima estiver em −12 dBm, por exemplo, 100 % dá exatamente −12 dBm
e 50 % dá −24,5 dBm.

#### Calibrar o offset TX

Um Pluto sem relógio GPS emite um pouco ao lado da frequência definida. O
farol corrige a receção, mas não o emissor. Quanto se desvia, o StyXmtr mede
sozinho: **QTOC** emite durante pouco mais de 4 segundos um sinal de
medição via QO-100 e procura o próprio eco no downlink.

O sinal de medida sai com a potência de **Tune-PWR**. Baixe antes bastante a
Tune-PWR, senão o sinal distorce. A linha ao lado de **QTOC** também o lembra.
Enquanto o QTOC emite, *On Air* acende na barra de estado e a tecla PTT fica
vermelha.

O sinal de medição é um sinal PSK espalhado, com 1500 Hz de largura e o centro
1500 Hz acima da frequência de emissão (abaixo em LSB). Imagine-o como um ruído
discreto com impressão digital: na cascata quase não se nota, e mesmo assim o
StyXmtr reconhece-o com segurança. O sinal leva o seu indicativo e um número de
passagem. Assim o StyXmtr não confunde o eco nem com outras estações nem com uma
passagem anterior, e a avaliação sabe que o eco é o seu. O indicativo
introduz-se em Definições, **Rádio**. Se o campo ficar vazio, o
StyXmtr usa o registado. Se não houver nenhum, o StyXmtr pergunta-o na própria
linha ao primeiro toque em **QTOC**: escreva o indicativo, toque em **Start** e
a passagem começa. O indicativo fica guardado.

Antes de emitir, o StyXmtr verifica várias coisas. O farol tem de estar
sincronizado e o modo tem de ser USB ou LSB. Se o farol ainda não estiver
sincronizado, o **QTOC** não aceita o toque e diz isso na linha ao lado. A
frequência de emissão e a faixa de procura (±5 kHz) têm de ficar na parte SSB do
plano de banda. Também conta a faixa para modos digitais até 2700 Hz de largura
de banda, no uplink de 2400,080 a 2400,150 MHz (downlink de 10489,580 a
10489,650 MHz). O sinal de medida tem 1500 Hz de largura e cabe lá. A correção
pelo farol também tem de estar ligada (*Definições > Rádio*), senão o
StyXmtr mediria também a deriva do LNB. Se estiver desligada, o **QTOC** também
não aceita o clique e diz isso na linha ao lado. Se for desligada durante uma
passagem, o StyXmtr deixa de emitir. O canal tem de estar livre; o StyXmtr
escuta-o durante 2 segundos. O StyXmtr não vigia a força com que o seu eco
chega; a potência depende de si. Emite-se com a potência TX-Tune. Mais vale
começar baixo: o eco pode ficar abaixo do ruído. Ao arrancar, o StyXmtr desliga
RIT, Auto-RIT e NR para não falsearem a medição. A compensação de offset
fica como está: mede-se o que ainda falta além dela. USB passa a USB-D e LSB a
LSB-D, para o sinal de medida sair sem compressor. No fim da passagem, o StyXmtr repõe
o modo, RIT, Auto-RIT e NR como estavam.

A que distância do farol central (10489,750 MHz) se pode usar o QTOC? À volta
dele estão livres de 10489,655 a 10489,740 MHz e de 10489,765 a 10489,845 MHz.
Toda a janela onde o eco pode cair tem de ficar dentro de um deles. Vai 6 kHz
para cada lado do centro do sinal: 5 kHz de margem de procura e 1 kHz para
metade da largura do sinal com alguma folga. Em USB o centro do sinal fica
1,5 kHz acima do VFO. Abaixo do farol, o VFO pode estar no máximo em
10489,7325 MHz, 17,5 kHz abaixo. Acima, o QTOC funciona a partir de
10489,7695 MHz, 19,5 kHz acima. Em LSB o centro do sinal fica 1,5 kHz abaixo do
VFO; então valem no máximo 10489,7355 MHz e no mínimo 10489,7725 MHz. Se o VFO
estiver mais perto do farol, o QTOC não emite, e a linha ao lado diz de onde a
onde o sinal chegaria.

O XIT fica ligado durante a medição. Com ele pode trazer um erro de emissão
grande para dentro da janela de procura: o StyXmtr procura o eco à volta da
frequência do VFO, mas o sinal de medida sai deslocado pelo valor do XIT. Se o
seu eco chegar, por exemplo, 7 kHz alto demais, ponha o XIT em −2500 Hz. Assim
cai a 4,5 kHz da frequência do VFO, dentro da janela de procura. A proposta já
inclui o desvio do XIT.

Durante a passagem, a linha ao lado diz o que está a acontecer. Um segundo
toque em **QTOC** interrompe, e o emissor fica livre de imediato. PTT,
Tune e mudanças de frequência ficam bloqueados enquanto a calibração decorre.

No fim, a linha mostra o desvio medido, a relação sinal/ruído C/N0 e o offset TX
proposto. O StyXmtr não aplica nada sozinho. Só **Apply offset** introduz a
proposta como offset TX (Definições, Rádio), e aplica-se de imediato.
Logo a seguir, o StyXmtr inicia sozinho uma passagem de controlo com o novo
offset. Se o desvio ficar em 5 Hz ou menos, a linha fica verde e o emissor está
calibrado. Como o RIT e o XIT foram ajustados contra o erro de emissão antigo, o
StyXmtr põe ambos os desvios a 0. Só agora, antes da passagem de controlo,
desliga o XIT, porque o seu desvio já faz parte do novo offset TX. O RIT e o XIT
ficam desligados depois da passagem de controlo.

Se o StyXmtr não encontrar eco, a linha dá o motivo e não há proposta. O mais
comum é a potência TX-Tune ser demasiado baixa, o canal estar ocupado ou o
desvio passar de 5 kHz. Um eco fraco não tem de chegar sem erros: o StyXmtr
compara os 80 bits com o que enviou, e bastam 64 acertos. Um sinal alheio acerta
em média só 40. Mesmo assim, o Pluto tem de dar potência suficiente. Numa
estação com Pluto e parábola, o StyXmtr leu o eco sem falhas entre −12 dBm e
0 dBm de saída. Se uma passagem acabar sem resultado, o StyXmtr guarda a
gravação de receção na pasta StyXmtr/QTOC; ficam as dez últimas. Ajudam a
perceber uma falha.

Às vezes o QTOC avisa, por exemplo: «A frequência de emissão deslocou-se
durante a medida (5,8 Hz, permitidos 5,0 Hz). Medida descartada, repita o
QTOC.» Essa medida é feita no preâmbulo. O preâmbulo é o início do sinal de
medida, pouco mais de um segundo de portadora pura. O StyXmtr mede a sua
frequência em cada um dos quatro quartos. Se os quartos distarem mais de 5 Hz,
o emissor deslocou-se durante a medida. O StyXmtr não confia então no
resultado e não propõe offset. A causa habitual: um Pluto sem relógio externo
aquece ao emitir e deriva alguns hertz. Numa estação que de resto media
corretamente foram uma vez 2,9 Hz. Prima simplesmente **QTOC** mais uma vez;
um Pluto já quente deriva menos. Com uma referência estável, um GPSDO ou um
relógio externo, a deriva nem chega a aparecer.

Por baixo de **Apply offset** está **QTOC-Decode**. Com a caixa marcada, o
StyXmtr lê também os sinais de medida QTOC de outras estações na frequência
ajustada. Procura onde ficaria um sinal emitido a partir dessa frequência,
1500 Hz acima (abaixo em LSB), numa largura de ±3 kHz. Quando o StyXmtr
reconhece uma trama, o indicativo aparece a verde por cima do bandscope, mesmo
sobre a frequência de emissão (VFO) da estação, ou seja 1500 Hz abaixo do centro
do sinal (acima em LSB), tal como a marca FreeDV e as marcas de memória. Ao fim
de 5 segundos desaparece. Um clique sobre ele sintoniza a frequência a partir da
qual a estação emitiu. O seu próprio eco também aparece ali quando carrega em
**QTOC**.

Com outra estação, o StyXmtr não sabe de antemão o que vem na trama. Por isso
aqui só conta uma trama com soma de verificação correta, e o sinal tem de ser um
pouco mais forte do que o seu próprio eco. O StyXmtr analisa os últimos
8 segundos a cada 3 segundos, por isso o indicativo aparece alguns segundos
depois do fim da trama. A caixa fica memorizada e só atua em QO-100. O capítulo
16 descreve com exatidão como o sinal é construído, para que outros programas
também possam emitir e ler QTOC.

### 7.2 Secção Transmissão

![A secção Transmissão com as suas três colunas.](images/pt/rig_tx.png)

A secção tem três colunas. A potência de emissão define-a com **PWR** na barra
lateral, sob o título Transmit (ponto 4.1).

Na primeira coluna estão os controlos que ajudam a sua voz a impor-se. O **Compressor** levanta as
sílabas baixas e segura as fortes. **Compressão** define a sua intensidade,
de 1 a 10. Na segunda coluna, **Corte** corta ainda os picos mais altos, de 0 a 10 dB. Com
**Corte na envoltória**, o StyXmtr não corta as amostras uma a uma, mas o
contorno do sinal, e depois volta a filtrar para a sua banda lateral. Assim o
seu sinal fica mais forte sem que a distorção vá parar ao lado da sua banda
lateral.

A terceira coluna dá forma ao som. **TBW** escolhe a largura de banda de
emissão: *WIDE* de 100 a 2900 Hz, *MID* de 300 a 2700 Hz, *NAR* de 500 a
2500 Hz. **Presença** realça ou atenua os agudos, de −6 a +10 dB.
**High-pass** (passa-alto) corta os graves abaixo de um valor entre 100 e 300 Hz, como
zumbidos ou passos, ou está desligado.

Se configurou um manipulador em *Definições > Manipulador CW*, aparece à direita
uma quarta coluna: **CW WPM** define a velocidade do manipulador, de 5 a 60
palavras por minuto.

**ANT TX** fica na barra lateral por cima de Mode assim que o seu Pluto tem
dois transmissores (firmware `2r2t`) e a transmissão está autorizada. Escolhe *ANT TX1* ou
*ANT TX2*, e o StyXmtr guarda a escolha para cada banda, à parte da antena de
receção. Só muda enquanto não está a transmitir. Se a mudança de banda pedir o
outro transmissor, o StyXmtr muda pouco antes da próxima transmissão. O
transmissor que não está em uso fica fechado por completo (−89,75 dB). A
indicação de potência está calibrada para TX1; vale a pena medir uma vez se o
TX2 dá o mesmo. Também isto requer o modo 2R2T.

### 7.3 Secção Áudio

Esta secção é uma pequena mesa de mistura para o seu microfone.

À esquerda está o **Microfone** com o indicador de nível. **+20 dB** ajuda
microfones pouco sensíveis, e o **Ganho** ao lado vai de −20 a +30 dB.

Ao lado está o **Equalizador**, com um corte de graves e onze bandas de
±12 dB cada, entre o microfone e o emissor. Guarda as suas definições como
**preset** com um nome, volta a chamá-las ou apaga-as. O preset *Flat* põe
todas as bandas a 0 dB e não pode ser substituído. A lista mostra o preset que vale
nesse momento, também depois de reiniciar. Se depois mexer num controlo,
volta a aparecer «– Preset –».

O controlo **Low**, à esquerda do equalizador, é o corte de graves, um filtro
suave contra passos e ressonâncias de 50 a 300 Hz (50 significa desligado).
Parece-se com **High-pass** da secção Transmissão, mas fica noutro lugar. O Low atua
no início do caminho do microfone, antes do ganho e do VOX. Assim, passos,
pancadas na mesa ou zumbido já não ativam o VOX, e o Monitor e o Recording
também ouvem o corte. O Low pertence ao conjunto AF, por isso cada microfone tem
o seu valor. O high-pass fica mais adiante, na cadeia de emissão antes do
compressor, e corta de forma abrupta. Para o que emite, normalmente basta
sozinho: com high-pass a 150 Hz e TBW *MID* a partir de 300 Hz, um Low abaixo
de 300 Hz pouco muda no sinal emitido. As bandas de 100 a 280 Hz não cortam
nada; apenas sobem ou baixam a sua zona.

À direita da lista de presets está **Monitor**. Com ele ouve o seu microfone
na saída de áudio tal como sairia: depois do Mic NR, do equalizador e do ganho.
Assim ajusta o equalizador sem entrar no ar. Use auscultadores, senão o
altifalante realimenta o microfone. O volume AF também vale para o monitor.
Depois de cada arranque está desligado.

À direita do equalizador está o **VOX**. Passa sozinho para emissão quando fala, por isso não
precisa de nenhuma tecla. **Limiar** define a partir de que nível isso
acontece (−70 a 0 dBFS). **Atraso** mantém o PTT até 2 segundos depois do
último som, para que não caia em pausas curtas. **Anti-VOX** evita que a
outra estação, a sair do altifalante, dispare o VOX. Para isso, o StyXmtr
compara o que entra no microfone com o que sai do altifalante. Quanto mais
alto puser o anti-VOX (0 a 100 %), mais claramente a sua voz tem de se
sobrepor ao áudio de receção. 0 desliga-o.

Mais à direita ficam os botões **RX Mute**, **Roger beep** e **CW ID**. Os três vêm do próprio StyXmtr, não do Pluto. **RX Mute** baixa a receção no QO-100 durante a emissão, e **Prof. mute** define quanto: 100 % significa silêncio. Nas bandas diretas, a receção fica de qualquer modo totalmente em silêncio ao emitir. **Roger beep** acrescenta um breve tom Quindar ao largar o PTT, em USB e LSB, e **Nível beep** ajusta o seu volume, de −60 a 0 dB (por omissão −10 dB). **CW ID** envia em vez disso o seu próprio indicativo em Morse, como tom de 650 Hz e à velocidade definida em *Manipulador CW* como WPM. O indicativo vem de *Definições > Rádio*; sem indicativo o botão fica cinzento. A CW ID tem o seu próprio **Nível ID**. O PTT fica premido até o indicativo sair, pouco mais de três segundos para seis caracteres a 20 WPM. Se premir o PTT antes, o StyXmtr interrompe a CW ID. Enquanto o Roger beep ou a CW ID ainda estão a sair depois de largar, o botão PTT mostra **PTT Roger-Peep** ou **PTT CW-ID**. Depois volta a mostrar **PTT**. Vale só um tipo de cada vez: ao ligar **CW ID**, **Roger beep** desliga-se, e vice-versa. Cada controlo fica por baixo do seu botão. Com VOX não há roger beep nem CW ID.

Tudo o que está nesta secção pertence ao conjunto AF ativo (ponto 4.1): +20 dB,
ganho, equalizador com corte de graves e preset, VOX com limiar, atraso e
anti-VOX, RX-Mute com a sua profundidade e Roger-Peep e CW-ID,
cada um com o seu nível. O título
indica que conjunto vale, por exemplo *Áudio (conjunto AF 1)*. Ao mudar, o
StyXmtr guarda os valores com o conjunto antigo e vai buscar os do novo. Um
conjunto que nunca usou começa com os valores que valem nesse momento.

Altifalante e microfone dos dois conjuntos escolhem-se em *Definições > Áudio*.

### 7.4 Definições memorizadas

O StyXmtr lembra-se de quase tudo para o arranque seguinte: frequência, modo,
receção, emissão, microfone, VOX, equalizador, secções abertas e a posição da
janela. Só o AF Mute, o Mic Mute e a ajuda de sintonia voltam a estar
desligados depois do arranque. O RADE também não fica memorizado: se fechar o StyXmtr em RADE ou RADE V2, da próxima vez arranca em USB.

### 7.5 Secção Voice-Keyer

O voice-keyer tem oito memórias, de M1 a M8. Com **●** grava, até 30
segundos, e um segundo clique termina a gravação. Um clique na memória
emite-a de imediato. Com **Repetir** volta a tocar sem parar, com uma
**Pausa** de 1 a 120 segundos pelo meio. Um clique durante a emissão
interrompe-a.

O voice-keyer grava o sinal de áudio tal como o PC o fornece. O StyXmtr não o
processa pelo caminho: nem os +20 dB, nem o ganho, nem o equalizador atuam
sobre a gravação. Só ao emitir é que ela toma o lugar do microfone e passa
pelas mesmas definições que a sua voz. Por isso, se mais tarde mudar o
equalizador, também as gravações guardadas soam de forma diferente, sem que
tenha de as gravar de novo.

As gravações ficam guardadas como `m1.wav` a `m8.wav` na pasta `VoiceKeyer`
ao lado do `StyXmtr.ini`, ou seja, em `~/StyXmtr/VoiceKeyer`, no Windows
`C:\Users\<nome>\StyXmtr\VoiceKeyer`. Se já gravou com uma versão
anterior, o StyXmtr copia essas gravações para lá uma vez, no primeiro
arranque. A pasta antiga fica como está.

Cada gravação é um ficheiro WAV: PCM, mono, 16 bits, 16 kHz. Neste formato
também pode colocar na pasta anúncios próprios, por exemplo de um editor de
áudio, com o nome da memória, ou seja, `m3.wav` para M3. Um ficheiro noutro
formato o StyXmtr mostra-o como memória vazia e não o reproduz.

### 7.6 Secção FreeDV: RADE

RADE é a voz digital do FreeDV. Uma rede neuronal empacota a sua voz num sinal
de dados e desempacota-a de novo no recetor. Escolha **RADE** ou **RADE V2** e
fale como em SSB. Os dois lados precisam da mesma versão.

**Nota:** o FreeDV lançou o RADE V1 e o V2 como formas de onda definitivas
em dezembro de 2026. O StyXmtr calcula com o rade_c 2.0.0, a versão oficial em
C. O StyXmtr ainda não foi verificado com o FreeDV 3.0 final, porque esse
programa ainda não saiu.

Na receção, a secção mostra se o RADE está sincronizado, juntamente com o
desvio de frequência e a relação sinal/ruído. O RADE precisa de bastante mais
potência do que um tom para chegar com segurança.

O RADE V2 só sincroniza se o sinal estiver no máximo cerca de 31 Hz fora da
frequência prevista. Se estiver mais longe, até cerca de 90 Hz, a secção mostra
*desafinado, VFO mais alto* ou *desafinado, VFO mais baixo*. De fábrica,
ajuda aqui o **AFC**, o botão por baixo de **RADE V2**: a receção salta uma vez
60 Hz na direção do sinal e costuma sincronizar após cerca de dois segundos. Se
não conseguir em três segundos, ou quando a passagem termina, volta atrás. O VFO e a frequência de emissão não
se mexem, e o desvio mostrado é o real. O correspondente continua, portanto, a
ouvi-lo desviado nesse valor, até que um dos dois corrija a sintonia. Sem AFC,
rode o VFO no sentido indicado até o RADE sincronizar. A partir de cerca de 94 Hz de desvio, o V2 pode
sincronizar numa portadora errada, e a voz fica incompreensível. No QO-100, a
correção pela baliza mantém normalmente o desvio muito abaixo disso.

O RADE V2 transmite, além da voz, também o indicativo, tal como o FreeDV 3.0.
O StyXmtr envia o indicativo definido em *Definições > Rádio* ou,
se estiver vazio, o registado. Um indicativo alterado vale a partir da próxima
ligação ao Pluto. Até oito caracteres cabem num ciclo de cerca de 4,5 s; os
mais longos, como VE3/KG6AOV/MM, precisam de dois. Um indicativo recebido
aparece numa lista na secção FreeDV, com a hora (UTC) e a frequência da outra
estação, como na Transcription. A linha mais recente fica em baixo, e
**Clear** esvazia a lista. Surge uma linha nova com outro indicativo ou uma
nova passagem. Além disso, o indicativo fica 30 segundos acima do espectro, na
frequência da outra estação, como no QTOC. Um clique sintoniza aí. O RADE V1
não transmite indicativo.

No QO-100, o RADE e o RADE V2 levam-no à frequência de chamada 10489,640
MHz, no VFO A e sem split. Se em RADE sair do segmento DIGI do plano de banda
(10489,580 a 10489,650 MHz), o modo volta a USB. Em *Definições → Rádio* pode permitir o FreeDV em todo o transponder NB. Por cima da cascata, a faixa de
spots mostra a marca **FreeDV**. Um clique nela sintoniza 10489,640 MHz e, de
origem, liga o RADE V2. Pode ocultar a marca em *Definições > Marcas de freq.* Se tiver
desmarcado o RADE e o RADE V2 em *Definições > Aparência*, desaparecem a secção
FreeDV e o seu botão. A marca passa então a sintonizar apenas.


### 7.7 Secção Recording

Recording existe nas duas disposições. A secção tem duas linhas: em cima o
áudio, em baixo I/Q.

**● Record** grava a receção tal como chega. A gravação
começa logo, um segundo clique termina-a. Enquanto decorre, o botão mostra há
quanto tempo. O ficheiro tem o nome da data e hora em UTC e da frequência em
kHz, por exemplo `20261125_143012UTC_10489750kHz.wav`. O StyXmtr guarda a
gravação sem lhe subir o nível, e o volume só atua no altifalante: a 10 % a
gravação fica tão forte como a 100 %.

Enquanto transmite, o Record grava também o seu microfone, tal como sai:
depois do Mic NR, do equalizador, do ganho e do Mic Mute. O voice keyer e o
Play também ficam no ficheiro. Receção e microfone ficam misturados numa só
pista. Pelo QO-100 vai ouvir-se por isso duas vezes, diretamente e cerca de um
quarto de segundo depois vindo do satélite. Nos modos de dados o Record grava
só a receção, e a gravação I/Q nunca contém o microfone.

**▶ Play** transmite logo a última gravação. Com **File …** escolhe em vez
disso outro ficheiro WAV ou MP3, que o Play transmite depois. Durante a
reprodução o botão mostra quanto falta. Um segundo clique, o PTT ou o VOX
interrompem-na.

A reprodução segue o mesmo caminho do Voice-Keyer. O PTT liga-se e o ficheiro
toma o lugar do microfone. Passa pelo equalizador, Mic Mute e as definições de
Transmissão. Só +20 dB e o ganho do microfone não se aplicam, porque o
ficheiro já está no nível máximo. Em USB-D, LSB-D, CW-D e CW-R-D o Recording
não transmite, nem enquanto o Voice-Keyer transmite.

Pasta e formato definem-se em *Definições > Áudio* (ponto 10). Sem outra
escolha, as gravações ficam na pasta `StyXmtr/Aufnahmen` da sua pasta de
utilizador. O StyXmtr guarda o MP3 a 64 kbit/s mono.

**A linha I/Q.** Por baixo, o StyXmtr pode gravar todo o espectro que o Pluto
amostra, não só o áudio. Mais tarde reproduz-o como se fosse em direto. É
também assim que funciona o Data (IQ) Recording no SDR Console.

**● IQ Record** inicia a gravação, um segundo clique termina-a. Ao lado vê o
tamanho e o número de partes. O ficheiro vai para a mesma pasta das gravações
de áudio e tem o nome da data, da hora em UTC e do centro do espectro, por
exemplo `20261125_143012UTC_10489750kHz_IQ.wav`. Tem dois canais, I e Q, e
acima de 4 GB passa a RF64. A 1,344 MS/s, com 16 bits ocupa cerca de 19 GB por
hora. Com divisão, os ficheiros chamam-se `_001`, `_002` e assim por diante. Se
o disco não acompanhar, a linha indica blocos perdidos.

**▶ IQ Play** reproduz a última gravação I/Q, **IQ File …** escolhe outra. O
ficheiro toma então o lugar do Pluto. Cascata, desmodulação, filtros e S-meter
funcionam como em direto, e pode sintonizar livremente dentro da gravação. O
IQ Play junta sozinho as gravações divididas. O botão mostra o tempo restante.
No fim, ou após um segundo clique, o StyXmtr volta ao Pluto, na frequência de
antes.

Há alguns limites. O IQ Play precisa do Pluto ligado, porque é ele que dá o
ritmo, e a gravação tem de ter a mesma taxa de amostragem. Durante a
reprodução o StyXmtr não transmite nem grava nada de novo. Se o rig correr
noutro computador da rede, como o Pi junto à antena, não há linha I/Q. O StyXmtr
também reproduz outros ficheiros WAV com I e Q se a frequência central estiver
no nome, por exemplo `10489.550MHz` ou `10489550kHz`.

### 7.8 Secção HamDRM: transmitir e receber imagens e ficheiros

O HamDRM é SSTV digital, tal como o EasyPal e o QSSTV o usam. A imagem chega ou
exatamente como foi transmitida, ou com falhas que pode voltar a pedir. Não há
ruído na imagem como na SSTV analógica. A secção tem três colunas: Transmitir
com, Para transmitir e Imagem atual. Também ficheiros pequenos podem
ir por aqui.

**Nota:** o HamDRM é experimental. A transmissão está testada pelo QO-100. Uma imagem, uma mensagem e um
ficheiro chegaram completos através de um WebSDR. A troca com o EasyPal e o QSSTV
está testada no computador. Faltam a receção e o pedido de segmentos com uma
segunda estação por rádio.

![A secção HamDRM. À esquerda as definições para transmitir, à direita uma imagem a chegar.](images/pt/hamdrm.png)

**Receber.** Selecione USB-D. No segmento digital do QO-100, o *Mode Follow Bandplan*
(secção 5.1) trata disso. USB também serve, mas desligue aí o NR e o Auto notch, ambos
prejudicam o sinal. O **REQ Auto** só transmite em USB-D e LSB-D.
**Receive** inicia a procura. O StyXmtr reconhece sozinho o modo, a QAM e a
largura. À direita da imagem, uma barra mostra cada segmento que já chegou. O
indicativo, o nome do ficheiro e os dados do sinal estão na mesma moldura que a
imagem, à sua direita. Se a
outra estação transmitir sem RS, a imagem também vai crescendo, primeiro
desfocada, depois nítida. **Large** mostra-a em grande numa janela própria.
Quando tudo chegou, aparece aí «completo», e a barra fica toda verde. Com RS isso acontece antes de chegar o último segmento.

**Folder** passa da imagem para a lista das imagens e ficheiros recebidos. Um clique
numa entrada mostra-a, outro em Folder volta sem escolher nada. Os ficheiros ficam na
pasta `HamDRM`, junto das gravações (secção 7.7). Um duplo clique na imagem abre-a. O StyXmtr forma o nome do ficheiro com a hora, a frequência e
o indicativo. O que não é nem uma imagem nem um ficheiro permitido é
rejeitado. Enquanto transmite, a receção
pausa. O Receive está ligado após a instalação: esperar quase não custa
cálculo, e assim não perde nenhuma emissão. Se o
desligar, continua desligado no próximo arranque do programa. O **Preset** para
computadores pouco potentes também o desliga.

**Transmitir.** **Add …** põe imagens na lista; são transmitidas as assinaladas.
Ambas as listas mostram uma pequena pré-visualização de cada imagem; nos ficheiros,
a extensão. O StyXmtr reduz primeiro as imagens e mostra a duração no botão **Send**. O Send
transmite uma após a outra, **Stop** interrompe de imediato. O que já foi transmitido
perde a marca, e o próximo Send não o repete. Se definir um tempo em
**Repeat**, as marcas ficam e a ronda recomeça depois desse tempo, até carregar em
Stop. De fábrica, o Repeat está em «Desligado». Se o Receive estiver
ligado e estiver a chegar uma imagem, espera que termine.

Durante a transmissão há uma barra vermelha à direita na moldura da lista. No início está cheia e
esvazia-se até tudo ter saído. Ao lado lê quanto há para transmitir, quanto já saiu,
quanto dura a transmissão e quanto falta.

Para transmitir, o StyXmtr precisa do seu indicativo nas definições. A
transmissão faz-se em USB-D ou LSB-D. Noutro modo, o **Send** está bloqueado e
o StyXmtr indica por baixo o motivo.
O microfone e o roger beep ficam desligados. Se uma imagem demorar mais do que o
temporizador PTT permite (5 minutos de fábrica), o StyXmtr bloqueia a
transmissão. A frequência é escolhida por si; o StyXmtr não limita o HamDRM a uma
parte do plano de banda.

| Escolha | Efeito |
|---|---|
| Mode | A é o mais rápido, B suporta melhor o multipercurso, E ainda melhor |
| QAM | 4 chega com mais segurança e basta a partir de quase 6 dB de S/N. 16 e 64 são mais rápidos, mas precisam de mais: 16 a partir de 11 dB, 64 a partir de 16 dB, sempre em modo A |
| Width | largura do sinal, 2,3 ou 2,5 kHz |
| RS | proteção contra erros em toda a imagem. RS1 repõe até 12 % de segmentos perdidos, RS2 25 %, RS3 37 %, RS4 50 %. Em troca, a transmissão demora mais |
| Size | lado maior da imagem, de 320 a 1280 píxeis. As imagens mais pequenas ficam como estão. Com 1280 píxeis uma imagem demora muito: pouco mais de sete minutos com 4-QAM, mais do que o temporizador PTT permite de fábrica, e pouco mais de três minutos com 16-QAM, no modo A com RS1 e *Normal* |
| Quality | *High* fica melhor e demora mais |

De fábrica estão A, 4-QAM e RS1. Assim, uma imagem típica de 320 píxeis demora
pouco menos de um minuto.

O StyXmtr transmite as imagens pequenas sempre sem RS, mesmo que esteja escolhido.
Com RS, o EasyPal muitas vezes não mostra transmissões tão curtas. Com RS1 no modo
A, o limite fica em cerca de 3 kB com 4-QAM, 8 kB com 16-QAM e 12 kB com 64-QAM.
Se faltar alguma coisa, o **Resend** ajuda.

Tenha atenção ao nível. O sinal tem picos altos e não tolera saturação. Se a
secção avisar que o ALC ou o limitador está a atuar, baixe a potência. No QO-100
vale a regra de sempre: não mais forte do que o farol.

No QO-100 transmita em USB-D. Em LSB-D o seu sinal fica abaixo da frequência
definida, e quem escuta ali em USB não recebe nada. Para o modo A com 4-QAM a
outra estação precisa de quase 6 dB de S/N; por rádio chegou uma imagem completa
com 7 dB. No QO-100 o melhor é 4-QAM: para 64-QAM o seu sinal teria de ser mais de
10 dB mais forte e ficaria quase sempre acima do farol.

**Ler a própria transmissão.** O QO-100 é um satélite duplex, por isso pode ver-se a
si próprio. Marque **Ler a própria transmissão** e ligue o Receive. Ao transmitir,
«Imagem atual» mostra o que volta do satélite, com segmentos e S/N. Assim ajusta a
potência: se o S/N for à justa, aumente um pouco, mas fique abaixo do farol. Nada é
guardado. Se antes havia uma imagem com falhas, ela volta a estar lá depois da
transmissão. Noutras bandas a marca não tem efeito. O S/N é o da sua estação; na outra
pode ser diferente.

**Recomendação.** Depois de uma transmissão lida, o StyXmtr sabe com que força o seu
sinal volta do QO-100 e propõe, por baixo de «Transmitir com», o modo mais rápido que
ainda passa com segurança. **Apply** ajusta assim Mode, QAM e RS. Nada muda sozinho.

| S/N | Recomendação |
|---|---|
| menos de 8 dB | A, 4-QAM, RS2, o sinal é fraco |
| de 8 a 14 dB | A, 4-QAM, RS1 |
| de 14 a 19 dB | A, 16-QAM, RS1 |
| a partir de 19 dB | A, 64-QAM, RS1 |

Inclui 3 dB de reserva. Se mudar a potência ou a banda, a medição deixa de valer e o
StyXmtr pede uma nova. Se a outra estação ouvir pior do que a sua, escolha antes um
degrau abaixo.

**Ficheiros.** Além de imagens, **Add …** aceita `.txt`, `.adi`, `.csv`, `.gpx` e
`.pdf`. Saem sem alterações; Size e Quality só valem para imagens. Tenha atenção à
duração: já 20 kB demoram com A e 4-QAM cerca de um minuto e meio.

Os ficheiros recebidos aparecem na lista com a sua extensão e ficam na pasta
`HamDRM/Files`. O StyXmtr só os guarda e nunca os abre. Um ficheiro vem de uma
estação alheia, por isso veja bem antes de o abrir. O EasyPal e o QSSTV
aceitam os cinco tipos. O EasyPal mostra ele próprio os textos e pode
abrir logo os outros ficheiros com o programa associado.

**Mensagens.** À direita da imagem atual escrevem-se textos curtos, por exemplo
«599, obrigado pela imagem, 73», até 200 caracteres. Se a janela for demasiado estreita,
as mensagens ficam por baixo das três colunas. **Send**, junto ao campo, transmite o
texto uma vez. Mesmo uma frase demora pouco mais de 20
segundos, porque o preâmbulo e o cabeçalho têm sempre a mesma duração. As mensagens
próprias aparecem na lista com o seu indicativo, em letra atenuada. A mais
recente está em cima e a barra de deslocamento leva às anteriores. **Stop**, em Para transmitir, interrompe; o texto fica então
no campo.

**Transmitir com Enter.** Se carregar em Enter no campo de texto, o StyXmtr só
transmite a mensagem numa frequência livre. Livre significa: há 3 segundos que não
chega nenhum sinal deste modo e o S/N no filtro está abaixo de 3 dB. Se a frequência
estiver ocupada, o texto fica no campo e por baixo aparece um aviso. Assim o StyXmtr
não deteta um sinal muito fraco, por isso escute também. **Send** transmite sempre
de imediato.

O EasyPal mostra as suas mensagens, e o que de lá sai com *Send Text* aparece no
StyXmtr. As letras acentuadas chegam bem. Os alfabetos que o EasyPal não conhece, como
o cirílico, só o StyXmtr os lê. As mensagens recebidas ficam também guardadas como
`.txt` em `HamDRM/Files`. A lista fica vazia depois de fechar o programa.

**Segmentos em falta.** Se a sua imagem tiver falhas, **REQ Missing** pede-as
à estação emissora. Para isso o StyXmtr vai brevemente para o ar. Até chegar o reenvio, a imagem e a barra
continuam a mostrar as falhas. Ao contrário, **Resend** aparece quando outra estação precisa
de segmentos de uma das suas imagens, com o indicativo, a quantidade e a duração
por baixo. Se várias estações pedirem, o StyXmtr junta os pedidos e um só reenvio
serve a todas. Sem a caixa **REQ Ack Auto**, o StyXmtr nunca
reenvia nada sozinho.

**Várias imagens com falhas.** Se uma estação enviar várias imagens seguidas, espere
pelo fim da série e clique uma vez em **REQ Missing**. O StyXmtr pede uma após outra
todas as imagens com falhas, cada uma uma vez, a começar pela última que se ouviu.
Também funciona se a última imagem estiver completa. Ao lado do botão vê-se quantas
faltam. Antes de cada novo pedido o StyXmtr espera pelo reenvio e mostra a contagem
decrescente; **Stop** cancela-a. Se não vier resposta, passa à imagem seguinte depois
de cerca de 20 segundos. Se mudar de frequência ou de modo, ou fechar a secção, o
StyXmtr deixa de pedir. Com **REQ Auto** tudo isto acontece sem clique. O StyXmtr
lembra-se das últimas oito transferências enquanto o Receive estiver ligado, e só pede
imagens da última hora na mesma frequência.

**REQ Auto.** Com esta caixa o StyXmtr pede os segmentos em falta sem
clique. Depois do fim da transmissão espera 5 a 8 segundos e mostra a contagem
decrescente; **Stop** cancela-a. A espera varia um pouco de cada vez, para que várias
estações não transmitam ao mesmo tempo. Por imagem saem no máximo dois pedidos, o
segundo só passados cerca de 20 segundos se nada de novo tiver chegado. Se
entretanto mudou de frequência, o StyXmtr não transmite. Escute a frequência mesmo assim: ali o StyXmtr
só reconhece HamDRM, não um contacto em SSB. Ative a caixa só enquanto estiver na
estação. Depois de cada arranque está desligada.

**REQ Ack Auto.** Com esta caixa o StyXmtr envia os segmentos pedidos sem
clique em **Resend**. Espera até que ninguém transmita HamDRM durante 10 segundos,
para que todas as estações possam pedir e um só reenvio sirva a todas. A contagem
decrescente aparece por baixo de **Send**; **Stop** cancela-a. Por imagem, o StyXmtr
reenvia no máximo três vezes, depois decide com **Resend**. Só funciona com o Receive
ligado e na frequência em que a imagem saiu. Também aqui: escute a frequência e ative
a caixa só enquanto estiver na estação. Desliga-se ao fechar a secção HamDRM e está
desligada depois de cada arranque.

**Autoteste.** Serve para experimentar REQ e Resend via QO-100 sozinho. Marque uma
imagem na lista, ligue **Receive**, **Autoteste**, **REQ Auto** e **REQ Ack Auto** e
carregue em **Send**. O StyXmtr trata então a sua transmissão como a de outra
estação e, na receção, deita fora um pedaço de propósito. A imagem sai completa.
Depois pede o pedaço que falta, ouve o próprio pedido pelo satélite e reenvia o
pedaço. Sem as duas caixas, clique em **REQ Missing** e **Resend**. Com ficheiros
funciona da mesma forma.

Para isso o StyXmtr transmite até três vezes, por isso escute primeiro a frequência.
Nada é guardado, nem na lista das imagens recebidas. Se o StyXmtr ouvir outra
estação, o teste termina. Só funciona no QO-100, e a caixa desliga-se ao fechar a
secção e depois de cada arranque. O teste não mostra o que acontece quando várias
estações pedem ao mesmo tempo. O teste precisa de duplex: se o rádio estiver em
*Simplex* (secção 3.1), a caixa está bloqueada.

**Mensagens no autoteste.** Se enviar uma mensagem com o autoteste ligado, ela
aparece duas vezes na lista com o seu indicativo: em letra atenuada, tal como saiu, e
em letra normal, tal como voltou do satélite. Aqui o StyXmtr não introduz nenhuma falha.

É possível reenviar segmentos das últimas oito imagens desde o arranque do
programa. Deixe o Receive ligado até a imagem estar completa: ao desligá-lo,
perdem-se os segmentos já recebidos.

### 7.9 Secção ALT-Modem: mais depressa ou com menos sinal

ALT significa **Adaptive LDPC Transfer**. É um modo próprio do StyXmtr para imagens,
ficheiros pequenos e mensagens. LDPC é uma proteção contra erros que a televisão por
satélite também usa: o emissor junta tanta informação adicional que o recetor calcula
sozinho as partes perturbadas. «Adaptive» quer dizer que escolhe entre seis níveis, de
lento e seguro a rápido. A vantagem: com o mesmo sinal, uma imagem sai cerca de duas vezes mais
depressa do que com o HamDRM. Ou ainda chega onde o HamDRM já não basta.

**Nota:** O ALT-Modem é experimental, e a outra estação também precisa do StyXmtr. O
EasyPal e o QSSTV não o entendem. Três dos seis níveis estão testados pelo QO-100.
Com a mesma potência, o QPSK ainda chegava completo quando o HamDRM já tinha falhas.
O pedido de partes em falta e as mensagens funcionaram ali no autoteste; com uma
segunda estação ainda nada disso foi testado.

O procedimento é aberto. O capítulo 17 descreve com exatidão como o sinal é
construído, para que também outros programas o possam emitir e ler.

![A secção ALT-Modem. Está disposta como o HamDRM, com apenas quatro escolhas à esquerda.](images/pt/alt_modem.png)

A secção está disposta como o HamDRM (secção 7.8) e usa-se da mesma forma: **Receive**, a
lista para transmitir, **Folder**, **Large**, **Repeat**, a leitura da própria transmissão, **Autoteste**, **REQ Missing**,
**REQ Auto**, **Resend**, **REQ Ack Auto** e as mensagens. Também aqui: USB ou USB-D, NR e
Auto notch desligados, e nunca mais forte do que o farol.

**Ler a própria transmissão** mostra, enquanto transmite via QO-100, o que volta do
satélite: imagem, segmentos e S/N. Assim vê se a sua potência chega, e depois o
StyXmtr pode recomendar-lhe um nível adequado.

**Autoteste** serve para praticar quando não há outra estação disponível. A sua
própria transmissão conta então como a de outra estação, e perde-se de propósito um
pedaço das imagens e dos ficheiros na receção. O pedaço é tão grande que nem os
blocos de reserva o substituem. Assim experimenta REQ e Resend sozinho. Para os
contactos normais, deixe a caixa desligada. Os passos estão na secção 7.8.

Em relação ao HamDRM, só muda o seguinte:

* **Mode** substitui Mode, QAM e Width e só vale para a sua própria emissão. Na receção não
  tem de ajustar nada: o StyXmtr reconhece o nível sozinho. Para isso, cada bloco traz o
  seu próprio identificador. Assim, a outra estação pode mudar de nível a qualquer momento,
  e também pode entrar a meio de uma emissão. Os blocos anteriores pede-os depois.
* **Reserve** acrescenta blocos adicionais no fim da transmissão. Um bloco é um pedaço da
  imagem e dura de 2 a 9 segundos conforme o nível. Cada bloco de reserva substitui
  qualquer bloco perdido pelo caminho, por exemplo por uma interferência breve. Assim, uma
  imagem chega muitas vezes completa sem que alguém tenha de pedir nada. De fábrica são
  10 %, ou seja, um bloco numa imagem de 12; com 20 % são dois. *off* desliga a reserva. As
  mensagens, os reenvios e, com 10 %, as imagens com menos de cinco blocos saem sem reserva.
* A outra estação pode estar até 320 Hz ao lado da sua frequência; com o HamDRM são só
  140 Hz. O seu filtro de receção tem, claro, de deixar passar o sinal. É o caso do FIL 0
  em USB-D.
* A receção conta em kB em vez de segmentos. A barra divide o ficheiro em partes iguais.
* Durante a emissão, uma barra vermelha à direita da lista mostra quanto falta. No início
  está cheia e no fim vazia. Ao lado lê a quantidade de dados, o que já saiu, a duração
  e o tempo restante, como na imagem abaixo.
* As mensagens saem depressa: com QPSK 1/2, uma frase curta demora pouco mais de
  2 segundos e um texto de 200 caracteres pouco mais de 4 segundos. Com o HamDRM são
  cerca de 20 segundos.
* As partes em falta saem automaticamente um nível mais seguro do que a imagem. O nível
  rápido era, pelos vistos, rápido demais.
* Uma imagem forma-se em dois passos: cedo vê o motivo inteiro, ainda desfocado.
  Depois fica nítido de cima para baixo, faixa a faixa, em oito faixas com 640 × 480
  píxeis. Se faltar uma parte, só fica desfocada a faixa a que pertence.
* Para isso usa um formato de imagem próprio. Com 640 píxeis precisa, em média, de cerca
  de metade dos dados do JPEG 2000 com o HamDRM. Uma versão mais antiga do StyXmtr não
  consegue ler estas imagens, por isso ponha as duas estações na mesma versão.
* O **REQ Auto** espera só 4 a 7 segundos e o **REQ Ack Auto** 9 segundos, porque o
  ALT-Modem deteta outra transmissão mais depressa do que o HamDRM.
* O que recebe está na pasta `ALT-Modem`. O StyXmtr guarda as imagens do seu próprio
  formato como PNG, e as muito grandes como JPEG, para que qualquer programa as abra.

![Uma emissão em curso. À direita da lista esvazia-se a barra vermelha, ao lado leem-se quantidades e tempos.](images/pt/alt_modem_tx.png)

| Mode | Recomendado com uma S/N | Duração de uma imagem de 640 × 480 píxeis, *Normal* |
|---|---|---|
| BPSK 1/2 | abaixo de 2,3 dB | 1:40 min |
| QPSK 1/2 | desde 2,3 dB | 0:50 min |
| QPSK 3/4 | desde 5,4 dB | 0:35 min |
| 8PSK 2/3 | desde 8 dB | 0:25 min |
| 16APSK 2/3 | desde 10,3 dB | 0:20 min |
| 16APSK 3/4 | desde 12 dB | 0:20 min |

As durações são sem reserva; os 10 % de fábrica acrescentam normalmente um bloco a uma imagem destas. São valores médios. Conforme o motivo, demora metade ou quase o dobro. Os
valores de S/N incluem 2 dB de reserva. Abaixo de −0,8 dB nem o BPSK 1/2 é seguro, e só
ajuda mais potência. De fábrica estão QPSK 1/2, 10 % de reserva, 640 píxeis e *Normal*. Se ler a sua própria transmissão pelo QO-100,
o StyXmtr propõe depois o nível adequado, e **Apply** ajusta-o.

**O que significa o offset em Hz.** Durante a receção, ao lado de Mode e S/N aparece um
valor como *+25 Hz*. O ALT-Modem emite sempre à volta de 1550 Hz no áudio. Se um sinal
chega a 1575 Hz, o StyXmtr mostra +25 Hz. Em USB, o sinal mais significa que a outra estação
está mais acima do que a sua frequência de receção. O StyXmtr mede-o nos símbolos conhecidos
que cada bloco contém. Por isso, o valor renova-se com cada bloco lido sem erros e depois
fica como está.

Inclui tudo o que afasta as duas estações: a frequência de emissão da outra estação, a sua
própria frequência de receção com o RIT e o resto da deriva do LNB que a correção pelo farol
deixa. O offset não diz qual das duas está desviada. Não tem de reajustar nada: até ±320 Hz,
o recetor corrige-o sozinho.

Se ler a sua própria emissão pelo QO-100, a outra estação deixa de contar. Com RIT e XIT
desligados e o farol travado, vê essencialmente o seu próprio erro de emissão. Com o **QTOC**
(secção 7.1) pode medi-lo e calibrá-lo com precisão.

## 8. QO-100: farol e farol multimédia

### 8.1 Secção Sinc. farol

O LNB da sua parabólica desloca-se com a temperatura, por vezes vários kHz.
Sem remédio, todas as estações derivariam lentamente pela cascata. Por isso o
StyXmtr procura, depois de abrir, os faróis do transponder e segue o farol
central. Mede quanto ele se afasta do valor nominal de 10489,750 MHz e retira
esse desvio na receção, como um GPS que confere continuamente a sua posição por
um farol marítimo.

Além da deriva do oscilador local (LO) do LNB, há outros desvios de frequência
que surgem no percurso de transmissão. O StyXmtr compensa-os da mesma forma:

* **Envelhecimento do OCXO no transponder do satélite:** desloca a frequência
  cerca de -170 Hz (dados de 12/2026) em relação ao valor nominal de 8089,50 MHz.
* **Desvio Doppler:** o satélite move-se lentamente em torno da sua posição
  nominal. Daí resultam cerca de ±30 Hz, com um período de um dia sideral.

*Fonte: Hans J. Hartfuss - DL2MDQ*

À esquerda vê o **Farol central** em espetro e cascata. Se a procura se enganar,
clique no farol. Fica então *fixado*, e **Auto** liberta-o de novo. O StyXmtr
memoriza-o para cada rádio em separado. **Decodificar** abre o texto do farol
(ponto 8.2). Ao centro, **Desvio** mostra o desvio medido nos últimos 5, 15 ou
60 minutos.

À direita está o **Estado**: *a procurar*, *travado* ou *perdido, mantido*.
Por baixo seguem-se o desvio, a deriva em Hz por minuto, a margem da
portadora, a qualidade e o número de medições. Se em *Seguimento fino* surgir
«sincronizado», um circuito de regulação mantém ainda a frequência com mais
precisão, como um cruise control que compensa sozinho pequenas subidas.

A procura só abrange ±600 kHz. Se o seu LNB tiver um oscilador diferente de
9750 MHz, introduza-o em *Definições > Rádio*.

### 8.2 Texto do farol

O farol central emite linhas de texto em PSK. A janela mostra-as bloco a
bloco com a hora, lidas sem codificação ou com correção de erros. Sem farol
sincronizado não há texto.

### 8.3 Secção Farol MM

O farol multimédia da AMSAT-DL emite logo abaixo do farol CW superior. Leva o
DX-cluster, os espetros dos dois transponders e boletins da AMSAT. O StyXmtr
lê-o sempre em paralelo enquanto o Pluto estiver no QO-100, esteja o VFO onde
estiver.

A secção mostra a receção (*a receber*, *demasiado fraco*, *a procurar*), a
qualidade de receção ao longo do tempo e os ficheiros que vão chegando. A
qualidade chama-se MER. Imagine um alvo: quanto mais juntos estiverem os
pontos recebidos em torno do centro, mais alto é o valor. Abaixo de cerca de
11 dB só passa uma parte dos quadros. Um ficheiro só está completo quando
chegaram todas as suas partes. As que faltam chegam na passagem seguinte.

**DX spots** abre uma janela com os spots do farol, o mais recente em cima.
Os spots aparecem também por cima da cascata. **History** mostra todos os
ficheiros guardados, também os de sessões anteriores, e *Show* abre um só.
O StyXmtr guarda os ficheiros completos na pasta `mmbeacon` da pasta de
dados.


## 9. Trabalhar com outros programas

### 9.1 WSJT-X e FreeDV

Para que o WSJT-X ou o FreeDV possam comandar o StyXmtr, o StyXmtr fala o
protocolo do `rigctld` do Hamlib. É uma espécie de língua comum que quase todos
os programas de rádio entendem. Ligue a saída em *Definições > Interfaces*,
ou arranque com `--rigctld`. No WSJT-X defina então:

* Rig: *Hamlib NET rigctl*, endereço `127.0.0.1:4532`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*

O áudio passa por um cabo virtual (por exemplo, VB-Cable). É uma placa de som
que só existe dentro do computador: o que um programa toca nela, o outro
ouve. *Definições > Áudio* tem para isso uma via de dados própria: *Saída para
o programa de dados* e *Entrada do programa de dados*. Assim que escolher
USB-D ou LSB-D, o StyXmtr usa estes cabos em vez do altifalante e do
microfone, e volta a mudar quando muda de modo outra vez. Escolha os mesmos
cabos no WSJT-X.

Se não precisar de cabo, por exemplo porque o WSJT-X recebe o áudio por TCI ou
porque usa o HamDRM, escolha **sem cabo**. O StyXmtr não abre então nenhuma
placa de som. Recording, HamDRM, o ALT-Modem e TCI continuam a receber o áudio.
Com a entrada em *sem cabo*, a tecla PTT fica bloqueada, porque não chegaria
áudio. Por TCI, HamDRM e ALT-Modem pode continuar a emitir. Os dados CW oferecem
a mesma escolha (ponto 9.6).

O áudio passa sem alterações: sem +20 dB, equalizador, ganho, Mic Mute,
AF, AF Mute, VOX, compressor e passa-alto. Os outros reguladores do
Conjunto AF 1 e do Conjunto AF 2 também não atuam aqui. Em vez disso vale um
nível fixo: por baixo da saída e por baixo da entrada há um campo **Nível** em
dB, de −30 a +12 dB, 0 dB de fábrica. O nível para o WSJT-X ajusta-se, por
isso, aí e não com o volume.

Para que se veja logo, nos modos de dados estes botões e reguladores aparecem
esbatidos e bloqueados, tal como o Voice-Keyer. Os seus ajustes mantêm-se e
voltam a valer assim que escolher, por exemplo, USB. PWR, ALC e o temporizador
de PTT continuam a atuar. O ponto 9.8 mostra todo o percurso do sinal na receção
e na emissão.

No QO-100 o áudio recebido chega em USB-D e LSB-D 0,15 s mais tarde do que em USB
e LSB. O StyXmtr espera esse tempo até ter a correção da baliza para esse preciso
momento. Assim desaparece quase todo o tremor do LNB, e o HamDRM recebe-se com
menos S/N. No WSJT-X o valor *DT* sobe cerca de 0,15 s, o que não afeta a
descodificação.

Ao mudar para USB-D ou LSB-D, o StyXmtr desliga RIT, XIT e o squelch (SQL).
Depois pode voltar a ligar RIT e XIT, se precisar.

Se a via de dados ficar em «igual ao altifalante» e «igual ao
microfone», também os dados passam pelo altifalante e pelo microfone.

O WSJT-X comuta pela mesma via que o PTT. Com `--no-tx` também não consegue
emitir.

**Sem cabo virtual: TCI.** O WSJT-X a partir da versão 3 e alguns outros
programas também falam TCI. O controlo, o áudio de receção e o áudio de emissão
seguem numa única ligação, por isso não precisa de cabo virtual. Ligue o
**Servidor TCI** em *Definições > Interfaces* ou arranque com `--tci`. No WSJT-X
defina:

* Rig: *TCI Client RX1*, endereço `127.0.0.1:50001`
* PTT: *CAT*
* Mode: *Data/Pkt*
* Split: *None*
* ligue *Use TCI Audio* e reinicie depois o WSJT-X

A porta muda-se ao lado do interruptor, se outro programa já a usar. O volume, o
AF Mute e os níveis em *Áudio* não atuam sobre o áudio por TCI. Enquanto um
programa emite por TCI, o microfone e a entrada de dados ficam calados. A
potência regula-se como habitualmente com PWR ou com o cursor *Pwr* do WSJT-X.

O áudio por TCI tem dois níveis próprios por baixo da porta: **Nível RX** para o
áudio que vai para o programa e **Nível TX** para o áudio que vem do programa.
Ambos vão de −30 a +12 dB e de fábrica estão em 0 dB. Atuam de imediato e em
todos os modos. Com o nível RX ajusta-se o indicador de nível do WSJT-X. Um
nível TX mais baixo reduz também a potência. O StyXmtr limita tudo o que passa
do máximo. Um sinal limitado fica distorcido, alarga-se e incomoda os vizinhos.
Por isso, suba o nível TX acima de 0 dB só se o programa fornecer nível a menos.
O aviso ao lado dos campos aparece então na cor de aviso.

O StyXmtr volta à receção quando o programa perde a ligação, quando não fornece
áudio durante três segundos ou quando carrega no botão PTT. Só se chega ao
servidor a partir do mesmo computador. Não transporta spots nem CW. Para o áudio
chegar, o próprio StyXmtr tem de conseguir abrir um altifalante ou uma saída.

**Comandos e leituras por TCI.** Um programa também pode regular por TCI a
largura do filtro, o volume, o AF Mute, o NR, o Auto Notch, o squelch e a HW AGC, e
ligar o TX-Tune. Em troca recebe o S-meter, a potência e a frequência de emissão.
Alguns valores são diferentes do que talvez espere:

* 0 dB de volume no programa são 100 % no controlo *AF*. Mais alto só no próprio
  StyXmtr.
* Num filtro de SSB o programa só move o limite exterior; o interior fica como no
  filtro escolhido.
* `AGC_GAIN` é no StyXmtr o **Ganho de RF** de 0 a 70 dB. Só atua com *HW AGC Off*.
  Com a HW AGC ligada, o Pluto regula o ganho sozinho e o StyXmtr não indica nenhum
  valor ao programa.
* O S-meter vem em dBm, S9 são −93 dBm. No QO-100 a baliza conta como S9, por isso
  ali o valor é uma comparação com a baliza.
* A potência é a da saída do Pluto, antes do seu amplificador, e mostra o pico. O
  StyXmtr não mede a ROE e por isso indica 0.
* No QO-100 o StyXmtr indica a frequência de emissão como no VFO, ou seja, no
  downlink.

Quando um programa liga o TX-Tune, o StyXmtr emite o sinal de Tune escolhido. Se a
ligação cair, o TX-Tune desliga-se logo.

**Split por TCI.** Um programa vê os dois VFO, pode sintonizar ambos e ligar ou
desligar o split. Para o programa, o canal 0 é sempre o VFO que está a ouvir e o
canal 1 o outro, mesmo quando recebe no VFO B. No WSJT-X funciona assim também
*Split: Rig*; *None* continua como antes.

Enquanto se emite em split, a frequência de emissão não muda, mesmo que um
programa a queira alterar. Se um programa ligou o split e termina a ligação, o
StyXmtr volta a desligá-lo. O split que ligou por si continua ligado. Alguns
programas, porém, desligam-no ao ligar-se, por exemplo o WSJT-X. Isto não permite
ouvir os dois VFO ao mesmo tempo. Se o serviço na bridge for mais antigo, os
programas não podem ligar o split.

**Dados I/Q por TCI.** Os skimmers e os programas de panorama não precisam do
áudio, mas de uma secção inteira da banda. Recebem-na como fluxo I/Q pela mesma
porta, e no StyXmtr não há mais nada a ligar. A largura da secção define-se no
programa: 48, 96, 192 ou 384 kHz. O transponder de banda estreita tem 500 kHz de
largura, por isso mesmo com 384 kHz só vê uma parte.

No início, a secção fica centrada na frequência de receção. Se depois rodar o
VFO, a secção fica parada. Só o segue quando se afasta do centro mais de 40 % da
largura definida, ou seja, cerca de 77 kHz com 192 kHz. Com vários programas a
funcionar, conta o que tem a secção mais estreita. A correção pela baliza vale
também para os dados I/Q. O volume, os filtros, a redução de ruído e os níveis
para TCI não atuam sobre eles.

Se o StyXmtr trabalhar pela rede, os dados I/Q vêm do serviço. Com 384 kHz são
pouco mais de 12 Mbit/s adicionais; por WLAN é melhor escolher uma largura menor.
Para isso, o serviço tem de ser tão recente como o programa; um mais antigo não
fornece I/Q.

### 9.2 LogRunner no mesmo Pluto

Em *Definições > Interfaces* ligue **Partilhar o equipamento com o
LogRunner**. O StyXmtr abre então a sua porta 52100. No controlo do TRX do
LogRunner escolha o Pluto, «O PlutoTRX corre» na rede, o endereço
`127.0.0.1:52100` e a chave que o StyXmtr mostra ao lado.

Ambos veem então a mesma cascata e ouvem a mesma receção. O PTT pertence a
quem comutou por último. Quem larga ou termina a ligação não tira nada ao
outro. Se o LogRunner sair, o StyXmtr continua a funcionar.


### 9.3 Superfícies de controlo e programas próprios

A mesma saída rigctld chega a quase tudo o que o StyXmtr oferece como
deslizador, escolha ou botão. Destina-se a superfícies de controlo como a
Logitech MX Creative Console ou um Loupedeck, e também aos seus próprios
scripts.

Onde o Hamlib conhece um nome, o StyXmtr usa esse nome com as unidades do
Hamlib. `L AF 0.5` põe o volume a meio do deslizador, ou seja, 100 %.
`U ANF 1` liga o auto-notch. Outros programas que falam Hamlib também
beneficiam. O que o Hamlib não conhece tem um nome próprio e usa as unidades
da janela: `L FILTER_WIDTH 1800` define a largura do filtro em 1800 Hz,
`L SCOPE_SPAN s25` o intervalo em ±25 kHz e `L SCOPE_ZOOM 4x` o zoom no modo
FIX ao quádruplo.

Os comandos principais:

* `L`/`l` para níveis e escolhas, `U`/`u` para interruptores. `l ?` e `U ?`
  listam os nomes.
* `J`/`j` e `Z`/`z` para o desvio RIT e XIT, `N`/`n` para o passo de
  sintonia.
* `V VFOA` ou `V VFOB`, `S 1` para split, `G` para A = B, A ⇄ B, mudança de
  banda e um passo acima ou abaixo.
* `E 3` seguido de `G TO_VFO` chama a tecla de memória 3, `G MEM_STORE`
  guarda lá frequência e modo. `\get_memories` indica que teclas estão
  ocupadas.
* `\send_voice_mem 2` reproduz M2 do voice keyer, `\stop_voice_mem` para-o,
  `\rec_voice_mem 2` grava.
* `\set_ptt_lease 1000` liga um homem-morto para esta ligação: quem emitiu
  tem de dar sinal com `\ptt_alive`, senão o StyXmtr solta ao fim de um
  segundo. Assim uma tecla PTT da superfície de controlo não fica presa.
* `\dump_controls` devolve a lista completa com os intervalos de valores.
  Uma superfície de controlo pode construir as suas teclas a partir dela.

Todos os nomes, unidades e intervalos estão em `docs/RIGCTLD.md`.

A emissão continua sujeita ao mesmo bloqueio que o PTT. Com `--no-tx` o
StyXmtr recusa também a potência, o TX tune e a reprodução do voice keyer. Ao
contrário do PTT, o TX tune e o voice keyer continuam quando a ligação
termina. Assim um script pode iniciar uma memória e desligar-se logo a
seguir. O TX tune para ao fim de 90 segundos no máximo, o voice keyer no fim
da gravação. Com *Repetir* continua até o parar.


### 9.4 Controladores MIDI

Um controlador MIDI com codificadores, teclas e faders comanda o StyXmtr tão
bem como o rato, e não precisa de ser caro. O StyXmtr aceita qualquer
controlador. Mostra-lhe uma vez que controlo deve fazer o quê, e ele
lembra-se. Para dois aparelhos comuns há uma atribuição já pronta.

Em *Definições > MIDI* escolhe primeiro a **Entrada**. Se o aparelho estiver
ligado, o StyXmtr abre-o logo. Se o ligar mais tarde, o StyXmtr dá por isso
em meio segundo, no máximo. Ao lado, **Último** mostra a última mensagem do
aparelho, por exemplo «CC 1, canal 1, valor 65». Assim vê logo se o
controlador envia alguma coisa, e o quê.

![Definições, página MIDI.](images/pt/settings_midi.png)

**Aprender.** Em *Nova atribuição* escolha uma função, prima *Aprender* e
depois mexa o controlo ou prima a tecla. Rode um codificador algumas posições
para a direita. É assim que o StyXmtr descobre como ele conta. Enquanto
aprende, nada chega ao Pluto, nem de uma tecla de PTT. Se o controlo já
estava atribuído, passa para a nova função.

Em baixo estão todas as atribuições com o seu **tipo**: *Tecla*, *Controle
(absoluto)* ou codificador. Os fabricantes contam uma posição do codificador
de três maneiras. A lista dá-lhes o nome pelos valores de uma posição para a
direita e para a esquerda: *Codificador 1/127*, *Codificador 65/63* e
*Codificador 1/65*. O primeiro e o terceiro parecem iguais ao rodar para a
direita. Se um codificador andar mal ao rodar para a esquerda, mude aqui o
tipo. *Remover* apaga uma atribuição. Tudo vale logo e mantém-se depois de
reiniciar.

**O que fazem as funções.** A maioria corresponde a um deslizador, uma
escolha ou um botão da janela. Um codificador muda um nível passo a passo,
um fader em toda a gama, e uma tecla sobre uma escolha avança uma opção.
Algumas comportam-se como no dialpad da consola Logitech:

* **VFO-DYN** sintoniza 1 Hz por posição quando roda devagar, e 10 Hz,
  100 Hz ou 1 kHz quando roda mais depressa. Se voltar para trás ou parar um
  instante, volta logo a 1 Hz. O sublinhado no mostrador da frequência fica
  em 1 Hz.
* **VFO (passo próprio)** sintoniza um passo por posição. O passo escolhe-se
  com *VFO STEP UP* e *VFO STEP DOWN* ou com as teclas *Passo 1 Hz* a
  *Passo 100 MHz*.
* Um **controlo absoluto no VFO** também serve, para aparelhos sem
  codificadores. Cada mudança conta então como uma posição. Nos extremos,
  porém, bate no fim.
* Mantidas, **repetem**: *Passo acima* e *Passo abaixo* a cada 0,1 s, o
  volume em passos de 5 % a cada 0,15 s, *Memória acima* e *abaixo* e
  *VFO STEP* a cada 0,4 s, *Banda acima* e *abaixo* a cada 0,5 s.
* **Conjunto AF 1** e **Conjunto AF 2** mudam altifalante e microfone (ponto
  4.1). A tecla do conjunto ativo acende-se se o aparelho tiver LED.
* **Memória 1 a 10**: um toque curto chama a memória. Se mantiver meio
  segundo, o StyXmtr guarda lá frequência, modo, filtro, NR e SQL.
* **Voice keyer M1 a M8**: um toque curto reproduz a memória. Se mantiver
  meio segundo, começa a gravação. O toque seguinte na mesma tecla termina-a.
* **MR1 a MR8 ligar/desligar**: um toque curto comuta o recetor Memory. Se mantiver
  meio segundo, guarda o VFO, como na janela. **MR1 a MR8 áudio
  ligar/desligar** mantém o seu áudio no altifalante; o toque seguinte solta-o. Só
  funciona enquanto o recetor está ligado. *MR1 > VFO* funciona como
  o botão MR > VFO da janela (secção 6.4).
* **Roger beep**, **CW ID** e **QTOC-Decode** ligam e desligam. *Transmitir QTOC*
  inicia a medição ou interrompe-a, *QTOC Apply* assume o valor.
* **PTT (manter)** só transmite enquanto a tecla estiver em baixo, no máximo o que o temporizador PTT permitir seguido (de fábrica 5 minutos, secção 10).
  Se alguém puxar o cabo, o StyXmtr larga o PTT de imediato. Com `--no-tx` o
  StyXmtr também não transmite por MIDI.
* **PTT (fixo)** passa a transmitir no primeiro toque e volta à receção no
  segundo, como o botão PTT do StyXmtr. Se o StyXmtr já estiver a transmitir,
  por exemplo a partir desse botão, um toque volta à receção. Também aqui vale o temporizador PTT. Se estiver em 0, o StyXmtr emite sem limite de tempo. Se alguém puxar o cabo,
  o StyXmtr volta de imediato à receção.

**LED e anéis de LED.** Escolha outra vez o aparelho em **Saída**, e o
controlador mostra o que vale. As teclas acendem para os interruptores
ligados, o modo atual, VFO A ou B, a memória em uso, o passo escolhido e o
farol automático. Voice keyer, tune e PTT acendem enquanto se transmite ou
grava. Os anéis de LED e os faders motorizados seguem o nível, mesmo quando
o muda com o rato. Um controlo que está a rodar fica em paz durante um terço
de segundo. De origem, o StyXmtr acende um LED com o valor 127. Se um
aparelho precisar de outro valor, o seu modelo indica-o. O StyXmtr não
controla cores.

**Modelos.** Em **Modelo** escolha uma atribuição pronta e prima
*Aplicar*. Ela substitui toda a atribuição anterior. Depois muda-a como de
costume. Se ainda não houver nada atribuído, o StyXmtr escolhe sozinho o
modelo certo quando liga o aparelho, pelo nome.

Vêm incluídos dois modelos. Derivámo-los das definições de fábrica dos
fabricantes e ainda não os experimentámos num aparelho real. Por isso o nome
termina em «(ungeprüft)», «não verificado» em alemão.

* **Behringer X-Touch Mini**: em modo padrão no canal 11. Os codificadores
  enviam valores absolutos de origem. Para sintonizar, ponha-os em relativo
  no X-Touch Editor e depois mude o tipo no StyXmtr.
* **Korg nanoKONTROL2**: em modo CC no canal 1. Os LED só seguem o StyXmtr
  quando o modo de LED está em *External* no Korg Kontrol Editor.

A sua própria atribuição guarda-se como modelo: escreva um nome e prima
*Guardar*. Fica como ficheiro JSON na pasta `MIDI` ao lado de `StyXmtr.ini`,
ou seja, em `~/StyXmtr/MIDI`. Daí pode passá-la a outros. Se um modelo seu
tiver o nome de um incluído, vale o seu. O formato do ficheiro está em
`docs/RIGCTLD.md`.

Sem controlador pode experimentar com um cabo MIDI virtual, como o loopMIDI
no Windows ou o bus IAC no Mac, e um teclado no ecrã como o VMPK.


### 9.5 Logitech MX Creative Console

O keypad e o dialpad da Logitech MX Creative Console comandam o StyXmtr de
duas maneiras. É o utilizador que escolhe:

* **Diretamente no StyXmtr**, sem software da Logitech. Funciona no Raspberry
  Pi, no Windows e no macOS. As atribuições fazem-se na página *Consola*
  das definições (secção 9.5.1).
* **Através do Logi Options+ e do plugin do StyXmtr**, no Windows e no macOS
  (secção 9.5.2). É o caminho para o Loupedeck CT e Live.

As duas coisas ao mesmo tempo não funcionam. Cada rotação do botão chegaria
duas vezes, uma pelo plugin e outra pelo StyXmtr.

#### 9.5.1 Diretamente no StyXmtr

O keypad liga-se pelo seu cabo USB. Emparelhe o dialpad uma vez nas
definições Bluetooth do sistema; depois o StyXmtr encontra-o sozinho. No Pi, o
script de instalação prepara os direitos necessários (secção 2.3).

Em *Definições > Consola* marque **Usar a MX Creative Console diretamente, sem
Logi Options+**. No Pi vem marcada de fábrica, no Windows e no macOS não. Por
baixo vê se o keypad e o dialpad estão ligados e o que premiu ou rodou por
último.

![Definições, página Consola.](images/pt/settings_console.png)

A imagem mostra os dois aparelhos vistos de cima, tal como estão à sua
frente. As nove teclas de imagem têm as mesmas imagens que o keypad. Para
atribuir:

1. Clique na imagem numa tecla, no botão grande, no rolo ou numa das quatro
   teclas do dialpad. Ou prima-a ou rode-a no aparelho: acende-se por um
   momento a amarelo na imagem e fica escolhida. Por baixo lê qual é o
   elemento e o que faz neste momento.
2. Escolha a função. O menu está ordenado por grupos como *VFO*, *Receção*,
   *Transmissão* ou *Modo*. Cada grupo abre para a direita. Para o botão e o rolo
   só oferece funções de rotação, para as teclas só funções de tecla.
3. Prima **Atribuir**. Ou prima **Aprender** e depois, no aparelho, a tecla ou
   o botão que deve receber a função. Se o elemento não servir para a função,
   o StyXmtr di-lo e continua à espera.

«– livre –» esvazia de novo um elemento.

**Páginas**: as teclas de imagem têm até oito páginas. As duas teclas
pequenas em baixo à esquerda do keypad mudam de página, tal como as setas na
imagem e a lista **Página**. A última página da lista está sempre vazia: o que
atribuir lá torna-se uma página nova. O dialpad é igual em todas as páginas.

**Modelos**: de fábrica está pronto o *StyXmtr de fábrica*. O botão grande
sintoniza com VFO-DYN, o rolo com o seu próprio passo. As teclas de imagem têm
memórias, NR, A/B, bandas e volume; a página 2 tem Modo, Filtro, HW AGC e os
passos fixos. Guarde a sua própria atribuição com um nome; vai para a pasta
`StyXmtr/Console`, ao lado do `StyXmtr.ini`. **Aplicar** substitui toda a
atribuição pelo modelo escolhido.

As teclas comportam-se como com o plugin (secção 9.5.2):

* **Memória**: um toque curto recupera, manter meio segundo guarda lá
  frequência, modo, filtro, NR e SQL.
* **Voice keyer M1 a M8**: um toque curto reproduz, manter grava.
* **RIT e XIT**: um toque curto comuta, manter põe o desvio a 0.
* **MR1 a MR8**: a tecla *ligar/desligar* mostra a frequência e acende-se enquanto o
  recetor Memory está ligado. Mantê-la meio segundo guarda o VFO. A tecla *áudio ligar/desligar* mostra ON ou OFF.
* **PTT (manter)** emite enquanto a tecla está em baixo. **PTT (fixo)** emite
  ao primeiro toque e recebe ao segundo. Ambos voltam à receção o mais tardar com o temporizador PTT (secção 10).
* Os interruptores acendem-se a laranja enquanto estão ligados; emissão e
  Tune a vermelho.

**VFO-DYN** no botão grande sintoniza em passos de 1 Hz a 1 kHz conforme a
velocidade de rotação, como no plugin: devagar 1, 2, 5 ou 10 Hz, mais depressa
25, 50 e 250 Hz, a rodar com força 500 Hz e 1 kHz. Ao largar, o passo desce
degrau a degrau até 1 Hz. Ao rodar para trás vale logo 1 Hz.

**Logi Options+ no mesmo computador**: enquanto o Options+ estiver ativo, o
StyXmtr deixa a consola em paz e mostra um aviso na página. O Options+
continua a funcionar em segundo plano, mesmo com a janela fechada. Tem então
duas opções:

* **Parar o Options+**: o botão do aviso termina os serviços do Options+, e o
  StyXmtr assume logo. Com isso também se desliga o plugin do StyXmtr no
  Options+. Depois de reiniciar o computador, o Options+ volta a funcionar e o
  StyXmtr devolve-lhe a consola.
* **Ficar com o Options+**: desmarque a caixa e trabalhe com o plugin como na
  secção 9.5.2.

#### 9.5.2 Através do Logi Options+ e do plugin

Com um plugin comanda o StyXmtr a partir do keypad e do dialpad da Logitech MX
Creative Console, e também de um Loupedeck CT ou Live. Funciona no Windows e
no macOS. No Raspberry Pi não, porque a Logitech não oferece lá o seu
software. Para isso deixe desmarcada a caixa em *Definições > Consola*.

Precisa de três coisas:

1. **Logi Options+** da Logitech. É com ele que configura a consola, e traz o
   Logi Plugin Service, que carrega os plugins.
2. **O plugin** `StyXmtr_<versão>.lplug4` do release do StyXmtr. Um duplo
   clique no ficheiro passa-o ao Logi Options+, que o instala depois de
   perguntar. Um plugin mais recente instala-se da mesma forma, por cima do
   anterior.
3. **A saída rigctld** do StyXmtr, em *Definições > Interfaces*. É por ela que
   o plugin fala com o StyXmtr, no mesmo computador, em `127.0.0.1:4532`.

No Logi Options+ escolha a consola e depois o plugin StyXmtr. As ações estão
em inglês e agrupadas, por exemplo *VFO*, *Receive*, *Transmit*, *Audio*,
*Scope*, *Memory* e *Voice keyer*. Arraste-as para teclas e botões
rotativos. Se o StyXmtr não estiver a correr ou a saída estiver desligada, as
teclas ficam cinzentas e os botões rotativos mostram «offline».

**Num botão rotativo** vão *VFO*, *VFO-DYN*, os níveis como *Volume*,
*Squelch* ou *Power* e as escolhas como *Mode*, *Band* ou *Filter*. *VFO* e
*VFO-DYN* comportam-se como descrito na secção 9.4: *VFO* com passo próprio,
premir o botão muda o passo, *VFO-DYN* de 1 Hz a 1 kHz conforme a velocidade
de rotação. Num nível, premir o botão liga ou desliga o interruptor
correspondente, por exemplo *Volume* o silêncio de áudio e *NR level* a
redução de ruído.

**Numa tecla** vão:

* os interruptores, por exemplo *NR (switch)* ou *Split (switch)*. Acendem a
  laranja enquanto estão ligados, *TX tune* a vermelho.
* as escolhas com *(next)*, por exemplo *Mode (next)*. Cada toque passa ao
  valor seguinte, e a tecla mostra-o.
* botões como *VFO A*, *A = B*, *Band up*, *USB*, *VFO STEP UP* ou *Beacon
  auto*. O modo atual, o VFO e o passo escolhido acendem.
* **Memory 1 a 10**: uma tecla ocupada mostra «M1» e por baixo a frequência,
  como por cima da cascata. Um toque curto chama, manter meio segundo guarda
  lá frequência e modo.
* **Voice keyer M1 a M8**: um toque curto reproduz, manter meio segundo
  começa a gravação, o toque seguinte termina-a. Vermelho enquanto se
  transmite ou grava.
* *AF-Set 1* e *AF-Set 2* no grupo *Audio* mudam altifalante e microfone e
  acendem-se a laranja enquanto o seu conjunto vale. Precisam do plugin 0.49.
* *AF UP* e *AF DOWN* para o volume em passos de 5 %, *TX Tune sine*,
  *two-tone* e *pulse* para o tune com um sinal fixo (outro toque para).
* **PTT (hold, key)**: só transmite enquanto a tecla estiver em baixo. Se a
  libertação se perder, o StyXmtr larga o PTT sozinho após um segundo sem
  sinal de vida, também se a ligação cair, e no máximo após 120 segundos.
  Este limite vem do próprio plugin. Se o temporizador PTT da secção 10 for mais curto, vale esse.
* **PTT (latch, key)**: o primeiro toque transmite, o segundo recebe. Se o
  StyXmtr já estiver a transmitir, um toque volta à receção. Em vez dos 120 segundos vale o temporizador PTT (secção 10). Se o
  plugin ou o Options+ falharem, o StyXmtr volta à receção após um segundo sem
  sinal de vida. É preciso o plugin 0.32 ou mais recente.

As teclas mantidas repetem como no controlador MIDI: passo acima e abaixo,
volume, memória acima e abaixo, tamanho do passo e banda.

### 9.6 Programas de CW e descodificadores de CW

Se manipula o CW a partir de um programa próprio, como o MorseKeyer, ou quer
que um descodificador leia em paralelo, use os modos **CW-D** e **CW-R-D**.
Estão na lista **Modo** ao lado de CW e CW-R.

A receção funciona como em CW e CW-R: CW-D escuta na banda lateral superior,
CW-R-D na inferior. O áudio chega ao programa sem processamento, como em USB-D,
ou seja, sem redução de ruído, equalizador nem AF Mute. Também aqui um nível
fixo substitui o volume, com campos **Nível** próprios por baixo da saída e da
entrada na parte *Dados CW*, 0 dB de fábrica. Os reguladores dos conjuntos AF
não atuam. Ao mudar para CW-D ou CW-R-D, o StyXmtr desliga RIT, XIT e SQL.
Depois pode voltar a ligar RIT e XIT. O ponto 9.8 explica o que mais muda.

O StyXmtr emite o tom fornecido pelo programa e desloca a frequência de
emissão pelo tom de CW. Se o programa gerar o tom com o mesmo tom do StyXmtr,
a portadora fica exatamente na frequência mostrada. Isto usa a via normal de
emissão, por isso o CW funciona também no QO-100. O PTT comanda-se como em
USB-D, com o botão PTT ou por rigctld (ponto 9.3). Nestes modos o VOX não
manipula.

As placas de som escolhem-se em *Definições > Áudio*, na parte *Dados CW*:
*Saída para o programa de CW* e *Entrada do programa de CW*. Estão separadas
da via de dados para USB-D e LSB-D, assim o WSJT-X e o programa de CW têm cada
um o seu próprio cabo virtual. Se os campos ficarem em «igual ao altifalante»
e «igual ao microfone», o CW-D usa o altifalante e o microfone.

Por rigctld, o StyXmtr indica CW-D como `CW` e CW-R-D como `CWR`. Se um
programa mudar para `CW` por rigctld, o StyXmtr passa para o CW normal.

Só para ler não precisa de um programa à parte: o StyXmtr tem um descodificador de
CW incorporado, ver o ponto 5.9.

### 9.7 Livro de registo com o Log4OM

O StyXmtr não tem livro de registo. Disso trata um programa de registo como o
Log4OM 2. Ele lê a frequência e o modo pela mesma saída rigctld que o WSJT-X.
Cada QSO que registar no Log4OM recebe assim a frequência, a banda e o modo do
StyXmtr, sem ter de escrever nada.

No StyXmtr, ligue a saída rigctld em *Definições > Interfaces* (secção 9.1).
No Log4OM, faça assim:

1. Abra *Settings > Program configuration > CAT Interface*.
2. Escolha **Hamlib** como interface e marque **Auto start CAT**.
3. Guarde com *Save and apply*.
4. Abra *Connect > CAT > Show CAT interface*. Escolha **NET rigctl** como
   rádio, introduza `127.0.0.1:4532` como endereço e ligue.

Quando a luz CAT verde em baixo no Log4OM acende e a frequência do StyXmtr
aparece em cima, a ligação funciona. Rode o VFO no StyXmtr e o Log4OM
acompanha.

O Log4OM e o WSJT-X podem usar a saída rigctld ao mesmo tempo. O StyXmtr
serve cada programa pela sua própria ligação.

Há duas coisas a saber. A saída só escuta neste computador, por isso o Log4OM
tem de correr no mesmo PC que o StyXmtr. E o Log4OM pode arrancar o seu
próprio rigctld para o Hamlib. Se este já ocupar a porta 4532, o StyXmtr
indica a porta como ocupada, ou o Log4OM não encontra nenhum rádio. Nesse caso
arranque o StyXmtr com `--rigctld-port 4533` e introduza `127.0.0.1:4533` no
Log4OM.


### 9.8 O que muda em USB-D, LSB-D, CW-D e CW-R-D

Em USB, LSB e CW, o StyXmtr prepara o áudio para o seu ouvido e a sua voz. Um
descodificador precisa do contrário. Avalia precisamente os pormenores finos que
uma redução de ruído ou um compressor altera. Por isso, nos quatro modos com o
**D**, o StyXmtr tira do caminho tudo o que só serve a voz. A banda lateral e a
frequência são as mesmas de USB, LSB, CW e CW-R.

#### Receção: do Pluto para o programa

| Etapa | USB, LSB, CW, CW-R | USB-D, LSB-D | CW-D, CW-R-D |
|---|---|---|---|
| HW AGC do Pluto | conforme definido | desliga ao mudar | desliga ao mudar |
| Filtro | conforme definido | ao mudar FIL 0, de 100 a 3600 Hz | ao mudar FIL 0, 500 Hz em torno do tom de CW |
| Correção da baliza no QO-100 | imediata | alinhada no tempo, o áudio chega 0,15 s mais tarde | imediata |
| Auto notch | em USB e LSB | não atua | não atua |
| DSP AGC | conforme definido, com Auto médio, em CW com tempos próprios | ao mudar Auto, lento | ao mudar Auto, lento |
| NR | conforme definido | não atua | não atua |
| Squelch | conforme definido | desliga ao mudar | desliga ao mudar |
| Volume | regulador *AF* | nível fixo *Dados* | nível fixo *Dados CW* |
| AF Mute, RX Mute | atuam | não atuam | não atuam |

**HW AGC:** Com *HW AGC Off* vale o **Ganho de RF** fixo da secção Receção. Assim, um
sinal forte algures na banda não esmaga toda a receção. Depois do filtro continua
a funcionar a **DSP AGC** do StyXmtr. Mantém o áudio na gama que a placa
de som trata bem e, depois de um sinal forte, demora algum tempo a voltar a subir.
Sobe ou desce ao mesmo tempo todos os sinais do filtro, por isso a distância entre
eles fica igual. Se não quiser controlo nenhum, mude para *DSP AGC Off* depois da
mudança (ponto 5.5).

**Filtro:** Em USB-D e LSB-D é suficientemente largo para o programa ver de uma
vez toda a gama de áudio habitual. Em CW-D e CW-R-D continua estreito. Com o tom
de CW de fábrica, 600 Hz, o programa ouve de 350 a 850 Hz.

**Correção da baliza:** O ponto 9.1 explica porque é que USB-D e LSB-D esperam
0,15 s. Em CW-D e CW-R-D não há essa espera.

**RX Mute:** No QO-100 o programa recebe o áudio também enquanto emite. Ouve,
portanto, o seu próprio sinal através do satélite. Nas bandas diretas a receção
fica muda durante a emissão, como sempre.

O que o StyXmtr ajusta ao mudar pode alterá-lo depois à mão, por exemplo escolher
um filtro mais estreito ou ligar a HW AGC. Ao voltar, valem de novo os seus valores
anteriores de HW AGC, DSP AGC, filtro, NR, Auto notch, squelch e AF. O StyXmtr não memoriza o
que aí alterou no modo de dados. Se passar apenas de um modo D para outro, tudo
fica como está.

**Por TCI** valem os dois níveis TCI do ponto 9.1 em vez dos campos *Nível*.

#### Emissão: do programa para o Pluto

| Etapa | USB, LSB | USB-D, LSB-D, CW-D, CW-R-D |
|---|---|---|
| Fonte | microfone, Voice-Keyer, Recording | entrada do programa |
| Mic NR, +20 dB, equalizador, MIC, Mic Mute | conforme definido | não atuam |
| VOX | conforme definido | não comuta |
| Nível | regulador *MIC* | nível fixo por baixo da entrada |
| High-pass, presença, compressor, corte | conforme definido | desligados |
| Largura de banda de emissão | *TBW* | sempre de 100 a 2800 Hz |
| ALC e limitador | atuam | atuam |
| Roger beep, CW ID | conforme definido | não são emitidos |
| PWR, temporizador de PTT | atuam | atuam |

**Largura de banda de emissão:** Em USB-D e LSB-D a receção vai até 3600 Hz, mas a
emissão só até 2800 Hz. No programa vê, portanto, também sinais em cuja
frequência de áudio não pode responder. Coloque o seu tom de emissão entre cerca
de 200 e 2700 Hz. Se a outra estação estiver mais acima, corrija o VFO.

**ALC e limitador** protegem o emissor da sobremodulação. Com dados devem ter o
mínimo possível que fazer, porque cada intervenção deforma o sinal, e um sinal
sobremodulado fica largo. Se o instrumento **ALC** se mexer durante a emissão, o
áudio está demasiado forte. Baixe então o nível no programa ou o campo **Nível**
por baixo da entrada. Mesmo sem ação do ALC, fique um pouco abaixo do nível
máximo. Tenha em conta que um áudio mais baixo também reduz a potência de
emissão, porque PWR se refere ao nível completo.

**Outros sons:** O que chega à entrada vai para o ar. Use por isso um cabo virtual
próprio, senão os sons do Windows ou de um navegador também vão parar à banda.

#### A frequência de emissão em CW-D e CW-R-D

Em USB-D e LSB-D a frequência mostrada é a portadora suprimida. Um tom de 1500 Hz
fica 1500 Hz acima em USB-D e 1500 Hz abaixo em LSB-D.

Já em CW-D e CW-R-D, o StyXmtr mostra a frequência em que está a sua portadora.
Para isso desloca a receção e a emissão pelo tom de CW, 600 Hz de fábrica. Se o
seu programa de CW também fornecer 600 Hz, bate certo. Com 700 Hz fica 100 Hz ao
lado: acima da frequência mostrada em CW-D, abaixo em CW-R-D.

Também aqui é o tom que é emitido. Em CW nas bandas diretas, o próprio StyXmtr
manipula uma portadora, com flancos suaves e 0,8 s de retenção do PTT. Em CW-D e
CW-R-D a velocidade e os flancos vêm do programa, e o PTT é comandado por si ou
pelo programa.

#### Se o programa descodifica mal

* Se mostrar nível a mais ou a menos, corrija o campo **Nível** por baixo da
  saída. O regulador *AF* não atua aqui.
* Fique aí, se possível, em 0 dB ou menos. Acima disso pode intervir um limitador,
  que mistura os sinais entre si.
* Se estreitou o filtro, faltam ao programa os sinais de fora. Escolha de novo
  FIL 0.
* Verifique se a redução de ruído e os efeitos sonoros também estão desligados no
  programa e nas definições de som do computador. O StyXmtr não tem influência
  sobre isso.

### 9.9 SSTV analógica com o QSSTV

Para imagens digitais, o HamDRM já vem integrado (secção 7.8). As imagens de SSTV
analógica enviam-se e recebem-se com um programa à parte, por exemplo o QSSTV.
Como no WSJT-X, o comando passa pela saída rigctld e o áudio por cabos virtuais.
Os nomes abaixo são os do QSSTV-Experimental 10.3.1.

No StyXmtr:

1. Ligue a saída rigctld em *Definições > Interfaces*.
2. Em *Definições > Áudio*, escolha um cabo virtual para *Saída para o programa
   de dados* e outro para *Entrada do programa de dados*. Use dois cabos
   separados, um para cada sentido.
3. Escolha o modo **USB-D**, ou **LSB-D** nos segmentos de banda em LSB. O
   StyXmtr só usa estes cabos nos modos de dados.

No QSSTV, abra *Options > Configuration*:

1. Na página *CAT*, marque **Enable Hamlib Cat Interface**.
2. Escolha **Hamlib NET rigctl** como *Radio Model*.
3. Em *Serial Port/Host*, apague o que lá estiver e escreva `127.0.0.1:4532`, sem
   `http://`. O campo parece uma lista pendente, mas pode escrever nele. A
   velocidade, a paridade e o handshake não importam aqui.
4. Ponha *PTT Control via* em **CAT (Data port)**.
5. Prima **Restart CAT Interface**.
6. Na página *Sound*, escolha os mesmos cabos que no StyXmtr. A saída do StyXmtr
   é a entrada do QSSTV e vice-versa.

As entradas da página *Frequencies* do QSSTV também mudam o modo. Escolha lá
`PKTUSB`, que no StyXmtr é USB-D, e `PKTLSB` para LSB-D. Com `USB`, o StyXmtr sai
do modo de dados e volta ao microfone.

#### Se o QSSTV não se ligar

* **Invalid parameter:** em *Serial Port/Host* ainda está uma porta série, no
  Windows `COM1` de fábrica, ou o endereço contém uma barra. Introduza
  `127.0.0.1:4532`.
* **failed to connect:** a saída rigctld está desligada, ou o StyXmtr usa outra
  porta.
* O QSSTV tem de correr no mesmo computador que o StyXmtr. A saída não aceita
  ligações de outros computadores.

### 9.10 Quem escuta onde: o StyXmtr-Reporter

No QO-100 só se ouve quem emite. Quem apenas escuta fica invisível. O
StyXmtr-Reporter muda isso: mostra que estação está a escutar em que frequência
do transponder de banda estreita. Assim, antes de chamar CQ, vê se há alguém por
perto. Encontra tudo em *Definições > StyXmtr-Reporter*.

Comunicar e consultar são coisas separadas. Pode usar a lista e as marcas sem
comunicar a sua própria frequência. De fábrica, ambas estão desligadas.

#### Comunicar a própria frequência

Introduza primeiro o seu indicativo em *Rádio*. Depois marque **Comunicar a
frequência de receção**. Da primeira vez, um aviso diz-lhe o que se torna
público, e nada é enviado até premir **Ligar**.

O StyXmtr comunica pouco depois de ligar ao rádio e, a seguir, a cada 5 minutos.
Se mudar de frequência ou de modo, segue uma nova comunicação, no máximo uma por
minuto. Enquanto ainda roda o VFO, o StyXmtr espera. As alterações abaixo de
100 Hz seguem com a comunicação regular seguinte. Só conta o recetor principal,
os recetores Memory ficam de fora.

A linha por baixo da caixa indica o estado, por exemplo «Comunicado às
14:05 UTC». Fora de 10489,500 a 10490,000 MHz, com o transponder simulado e
durante a reprodução I/Q, o StyXmtr não comunica nada.

#### O que os outros veem de si

São públicos o seu indicativo, a sua frequência de receção, o modo e a hora da
última comunicação. Qualquer pessoa os pode ler, no StyXmtr e no navegador, em
<https://logrunner.dl1egl.de/StyXmtr-Reporter/>. Lembre-se de que um indicativo
leva quase sempre a um nome e a uma morada, e de que a lista revela quando está
na estação.

Se desligar a função, desligar o rádio, sair do transponder de banda estreita ou
fechar o StyXmtr, a sua entrada desaparece de imediato. Se nesse momento faltar
a internet, o servidor apaga-a o mais tardar 60 minutos após a última
comunicação. Não há histórico: de cada indicativo fica só a última comunicação.

A política de privacidade (em inglês) tem os pormenores:
<https://logrunner.dl1egl.de/en/privacy-policy/>.

#### A lista

**Mostrar a lista** fecha as definições e abre uma janela própria com data, UTC,
frequência em kHz, indicativo e modo. Em cima, em **Comunicações dos últimos**,
escolhe até onde recua a lista, de 5 a 60 minutos. Um clique num cabeçalho
ordena, um segundo inverte a ordem. Um duplo clique numa linha ajusta a
frequência e o modo, mas não durante a emissão.

Enquanto a janela está aberta, o StyXmtr obtém a lista cerca de uma vez por
minuto. Em baixo indica-se de que hora é.

#### Os indicativos por cima da cascata

Com **Mostrar marcas do StyXmtr-Reporter**, os indicativos aparecem também por
cima da cascata, mesmo na frequência em que a estação escuta. Para isso a janela
não precisa de estar aberta, basta o rádio estar ligado. Um clique ajusta a
frequência e o modo; durante a emissão está bloqueado.

Se várias estações escutarem na mesma frequência, a seguir ao indicativo vem o
número das restantes, por exemplo «DL1EGL +3». Ao passar o rato por cima, o
StyXmtr mostra-as com frequência, modo e idade da comunicação. As suas memórias,
as marcas de frequência e as outras marcas mantêm o lugar. Quando o espaço
aperta, várias estações juntam-se numa marca, ou a marca é omitida. Na lista
estão sempre todas. O seu próprio indicativo não recebe marca.

Cada um introduz o seu próprio indicativo e ninguém o verifica. Além disso, uma
entrada só significa que o recetor está sintonizado ali. Se há alguém sentado ao
equipamento, o Reporter não sabe.

#### O letreiro de estado para a sua própria página web

Tem uma página web sua? Então pode pôr nela um pequeno letreiro que mostra se
está à escuta e onde. Com um ponto verde, diz por exemplo «Listening on 10 489
666 USB» (à escuta nessa frequência); com um cinzento, «Not listening right
now» (agora não está à escuta). O letreiro só existe em inglês. Para que mostre
alguma coisa, **Comunicar a frequência de receção** tem de estar ligado.

Nas linhas seguintes, ponha o seu indicativo em vez de DL1EGL, sem acrescentos
como /P. Este letreiro atualiza-se sozinho a cada 30 segundos:

```html
<iframe src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL"
  width="340" height="64" style="border:0;border-radius:6px"></iframe>
```

Se a sua página não aceitar um iframe, use a imagem. Só muda quando o visitante
volta a carregar a página:

```html
<a href="https://logrunner.dl1egl.de/StyXmtr-Reporter/"><img
  src="https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg"
  width="340" height="64" alt="StyXmtr-Reporter: DL1EGL"></a>
```

O aspeto claro ou escuro depende do dispositivo do visitante. Se a sua página for
sempre escura ou sempre clara, fixe o aspeto no endereço. Acrescente
`?theme=dark` (escuro) ou `?theme=light` (claro), no iframe logo a seguir ao
indicativo e na imagem a seguir a `.svg`:

```text
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL?theme=dark
https://logrunner.dl1egl.de/StyXmtr-Reporter/DL1EGL.svg?theme=dark
```

Se desligar a comunicação, o letreiro passa a «Not listening right now» da
próxima vez que for carregado. Se as comunicações simplesmente deixarem de
chegar, por exemplo por falta de internet, demora no máximo 11 minutos. Na
lista, o seu indicativo pode então continuar até 60 minutos. O letreiro só
mostra o que já é público. Por isso, qualquer outra pessoa também o pode pôr
com o seu indicativo.

## 10. Definições

*Settings*, à esquerda na barra de estado junto a *Connect*, abre uma janela
própria. Com os botões de cima escolhe a página. Estão por ordem alfabética no
idioma escolhido. *Relatório de erros*, *Registo* e *Sobre* ficam à parte, em
baixo à direita da janela. Esc
fecha a janela. O StyXmtr lembra o tamanho e a posição.

Se escreveu algo num campo e ainda não o confirmou com Enter, o StyXmtr
pergunta ao fechar. *Aplicar* guarda o valor como Enter, *Descartar* mantém o
anterior, *Cancelar* deixa a janela aberta.
As caixas de seleção e as listas pendentes aplicam-se de imediato. Se alterou
alguma desde que abriu a janela, o StyXmtr também pergunta ao fechar:
*Aplicar* mantém a alteração, *Descartar* repõe o estado da abertura.

Em **Aparência** escolhe em cima o idioma, que muda de imediato, e por baixo o
tema (escuro, claro ou como o sistema). Todos os números seguem também o idioma, por exemplo se antes das casas decimais vem uma vírgula ou um ponto. As frequências da indicação grande, da linha por baixo do bandscope e do rodapé separam sempre os milhares com um espaço. Os nomes de ficheiro e os registos ficam como estão. Sob o título **Bandscope** ajusta as **Linhas para spots DX** por cima da cascata e a **Altura do bandscope**.

Em **Janela principal** escolhe um layout. O StyXmtr traz três layouts padrão: o **Layout StyXmtr Def#1** põe todas as áreas umas por baixo das outras. O **Layout StyXmtr Def#2** e o **Layout StyXmtr Def#3** mostram em cima, por baixo da cascata, uma vista e por baixo os comandos; mais no ponto 4.5. Uma instalação nova arranca com o Def#2.
Cada layout guarda à parte **Ecrã inteiro**, **Fila de painéis 1**, **Fila de painéis 2**, as duas ordens e **Modos no menu Modo**. O que ajustar aí
vale para o layout escolhido nesse momento; se mudar de layout, estas
definições mudam com ele.

Além dos três layouts padrão, pode criar os seus. Um layout abrange tudo o que ajusta na página **Aparência**; só **Idioma**, **Tema de cores**, as definições de **Vista fina** e os três ajustes de **Recetores Memory** valem sempre para todos. As colunas do **User-Btn** também lhe pertencem. Os layouts padrão são fixos: enquanto um deles está ativo, as definições da página ficam cinzentas e uma linha a laranja diz porquê. Se mesmo assim clicar numa definição cinzenta, aqui ou na página **User-Btn**, abre-se um aviso de que primeiro tem de criar uma cópia sua. **Criar cópia** leva-o diretamente ao campo do nome por baixo da seleção. Para alterar algo, escreva um nome por baixo da seleção e clique em **Guardar**. O StyXmtr cria então uma cópia do layout escolhido com esse nome e passa para ela. Funciona como os presets do equalizador. A partir daí o seu layout guarda cada alteração de imediato. Se escolher um layout na lista, as suas definições valem logo. **Guardar** com o nome de um layout próprio substitui-o, **Apagar** remove o layout próprio escolhido e volta a valer o layout padrão da sua forma base, Def#1 ou Def#2. Os layouts padrão não podem ser substituídos nem apagados. No arranque seguinte vale o layout escolhido ao sair.

Quando o ponteiro do rato está sobre o bandscope grande, o StyXmtr mostra ao
lado a frequência para a qual um clique sintonizaria. Em **Frequência no
ponteiro do rato** escolhe a precisão: 1 Hz, 10 Hz, 100 Hz, 1 kHz, 10 kHz ou
100 kHz. Um clique encaixa então nesse passo e arredonda para cima ou para
baixo, para o valor mais próximo. Com 1 kHz, 10.489.751,600 kHz passa a
10.489.752,000 kHz. **Desligado** esconde a indicação e um clique sintoniza ao
hertz, como antes. De fábrica: «Ligado, passos de 1 Hz».

A **Área de estado** fica entre o Bandscope e a indicação grande de frequência e mostra num relance o que está ajustado. Na primeira linha estão AF-Set 1 e 2, AF Mute, RX Mute, Mic Mute, Mic NR e EQ, depois banda e modo, a seguir filtro, NR, Auto notch, HW AGC e SQL e, no fim, tantos recetores Memory quantos definiu em **Recetores Memory**. Na segunda linha seguem-se Record e IQ Record, depois PTT, VOX, Roger beep e CW ID, a seguir QTOC e, no fim, VFO A e VFO B, Split, RIT e XIT com o seu desvio, Auto-VFO e Auto-RIT. Um ponto separa os grupos. Se a janela for estreita, uma linha quebra. O que está ligado aparece claro, o que está desligado a cinzento. O que está silenciado aparece a laranja, uma gravação em curso e PTT ao emitir a vermelho e o descodificador QTOC a verde. Um recetor Memory só conta como ligado enquanto estiver ligado. Se retiver o áudio, aparece a verde. Escolha **Estado**, **Interativo** ou **Desligado**. Com **Interativo**, cada nome fica numa pequena moldura que fica azul assim que a função está ligada. Pode clicar nos mosaicos; comutam como o botão da função. Se uma função tiver vários valores, cada clique passa ao seguinte e, depois do último, recomeça. Isto vale para banda, modo, filtro, HW AGC e SQL. Um recetor Memory ocupado passa de desligado a ligado, depois a áudio retido e de novo a desligado. **PTT** emite ao primeiro clique e para ao segundo. O que não for possível no momento não reage ao clique. Com **Estado**, a área só mostra. A área de estado faz parte do layout. Nos três layouts padrão está desligada; pode ligá-la numa cópia própria. Assim o seu layout habitual não se desloca.

Sob o título **Coluna de comando** vêm **Instrumentos**, **Indicadores de nível** e **Inércia dos indicadores**. A secção 4.2 explica o que fazem Instrumentos, Indicadores de nível e Inércia. Depois vêm **Ecrã inteiro**, **Fila de painéis 1**, **Fila de painéis 2**, **Ordem da coluna esquerda** e **Ordem da coluna direita**.

**Ecrã inteiro** ocupa todo o ecrã, sem barra de título. Com a caixa
**O StyXmtr arranca em ecrã inteiro** marcada, o StyXmtr arranca assim. A tecla
**F11** liga-o e desliga-o a qualquer momento, mas só para a sessão em curso.
Não altera a caixa. **Esc** também sai do ecrã inteiro. Depois, o StyXmtr
fica sempre na janela normal com o último tamanho, mesmo que antes estivesse maximizado. Como no ecrã
inteiro falta o botão de fechar, aparece em baixo à direita na barra de estado o botão **Exit**. Pergunta antes de sair, tal como **Ctrl+Q**
(Cmd+Q no Mac). Se o StyXmtr estiver a emitir, primeiro o PTT é largado.

Com **Fila de painéis 2: Só um painel de cada vez** os botões de Audio a
Voice-Keyer comportam-se como as teclas de estação de um rádio antigo: ao
carregar num, o anterior salta. Assim só fica aberto um painel desta fila de
cada vez, e um segundo clique no mesmo botão fecha-o. Vale também para MIDI e a consola. No Def#1 a caixa está desmarcada, e então
pode abrir quantos quiser. No Def#2 e no Def#3 está marcada. Se a marcar com vários abertos, fica aberto o de
cima.

Com **Fila de painéis 1: Só um painel de cada vez** passa-se o mesmo com as visualizações Sinc. farol, Detalhe, Farol MM e Gráfico do S-meter. Sem a marca, todas as visualizações abertas ficam umas por baixo das outras. No Def#1 a caixa está desmarcada, no Def#2 e no Def#3 marcada.

Em **Modos no menu Modo** escolhe que modos oferece a lista **Modo** na barra
lateral. Os modos desmarcados só desaparecem daí; por MIDI e rigctld continuam
disponíveis. O modo atual fica sempre na lista.

Logo abaixo está a opção **Mode Follow Bandplan**. Ajusta o modo segundo o plano de banda
(secção 5.1) e vale para todos os layouts.

No fundo da página está o título **Recetores Memory**. Em **Número de recetores Memory** escolhe quantos recetores a coluna no bordo esquerdo mostra, de 1 a 8, sempre a partir de MR1. O número pertence ao layout: o Def#1 e o Def#3 mostram dois, o Def#2 mostra quatro. Em **Cabo de áudio virtual** pode dar a cada recetor mostrado um cabo próprio para outro programa (secção 6.4). Com dois recetores na coluna, aqui também há dois campos. Por baixo ajusta de uma vez os pequenos bandscopes de todos os recetores Memory: **Nível ref.** sobe ou desce a curva (−40 a +40 dB), **Amplitude** fixa quantos dB a altura mostra (20 a 120 dB) e **Divisão espetro | cascata** reparte a altura entre o espetro em cima e a cascata em baixo (15 a 85 %). De fábrica valem 0 dB, 60 dB e 38 | 62 %, como na vista de detalhe. Estes três valores não pertencem a nenhum layout e também se podem alterar num layout padrão.

As colunas ao lado da cascata estão divididas em grupos. Cada grupo tem um título com ▾ ou ▸: Instrumentos, Band/Mode, Receção (de Filter a SQL), VFO (da entrada de frequência ao Auto-RIT), Audio (de AF-Set 1 a Mic Mute) e Transmit (de VOX a PTT). Um clique no título fecha o grupo ou volta a abri-lo, assim esconde o que não precisa no momento. O StyXmtr lembra-se de quais grupos estão abertos. Na forma base do Def#1 também a Fila de painéis 1 e a Fila de painéis 2 recebem cada uma um título e podem ser fechadas.

Com **Ordem da coluna esquerda** e **Ordem da coluna direita** define o que fica nas duas colunas ao lado da cascata. Cada coluna tem sete lugares, o 1 em cima. À esquerda estão fixos os números, e ao lado de cada um escolhe numa lista: Instrumentos, Instrumentos RX, Instrumentos TX, Instrumentos de estado, Band/Mode, Receção, VFO, Audio, Transmit, GPO, na forma base do Def#1 também Fila de painéis 1 e Fila de painéis 2, e depois Clock Local, Clock UTC, Indicativo e Recetores Memory. Com **–** um lugar fica livre, e os grupos de baixo sobem.

Numa coluna cada grupo está só uma vez. Se escolher um grupo que já está noutro lugar da mesma coluna, os dois trocam de lugar. O mesmo grupo pode, porém, estar ao mesmo tempo à esquerda e à direita, por exemplo VFO dos dois lados. Os dois mostram então o mesmo, e um clique no cabeçalho recolhe o grupo dos dois lados. Os recetores Memory existem só uma vez: se os escolher numa coluna, saem da outra.

Cada layout padrão traz a sua própria ocupação. No Def#1 e no Def#2 a coluna direita tem 1 Clock UTC, 2 Instrumentos, 3 Band/Mode, 4 Receção, 5 VFO, 6 Audio, 7 Transmit. À esquerda, o Def#1 tem Indicativo, Recetores Memory, Fila de painéis 1 e Fila de painéis 2, o Def#2 Clock Local e os recetores Memory. O Def#3 distribui os instrumentos pelos dois lados: à esquerda Indicativo, Instrumentos RX, Band/Mode, Receção e Recetores Memory, à direita Instrumentos TX, VFO, Audio e Transmit. A ordem vale para Clássica e para Grupos.

**Instrumentos RX** mostra só AF, Nível, S e S/N, **Instrumentos TX** só ALC, MIC, PO e PTT. Os dois ficam sempre visíveis, mesmo que os instrumentos de resto comutem entre receção e emissão. **Instrumentos de estado** mostra Farol, FPGA e RF. Assim pode pôr, por exemplo, os instrumentos de emissão na coluna esquerda e os de receção na direita.

**Clock UTC** mostra a data e a hora em UTC ao minuto, por exemplo «2026-12-13  21:47  UTC». Assim nunca vai parar ao logbook uma hora errada. **Clock Local** mostra a hora local do seu computador e indica também a diferença para UTC, por exemplo «13/12/2026  22:47  UTC+1». Pode colocar um dos dois relógios ou os dois, também um por baixo do outro. **Indicativo** mostra o seu indicativo com a mesma letra e o mesmo tamanho da hora: o que introduziu em Rádio, senão o do seu registo. Com *Grupos* os três têm, como os outros, um cabeçalho para os recolher.

A coluna esquerda recolhe-se com o botão **<** à esquerda sobre o Bandscope e volta a abrir-se com **>**. Se na coluna esquerda não houver nada, a coluna e o botão desaparecem.

![Definições, página Aparência.](images/pt/settings_display.png)

Em **Áudio** escolhe um altifalante e um microfone para **Conjunto AF 1** e
**Conjunto AF 2** (ponto 4.1). Por baixo está a via de dados para USB-D e LSB-D com um nível fixo para saída e entrada
(ponto 9.1). Se estiver em «igual ao altifalante» ou «igual ao microfone», segue
o conjunto AF ativo.
À parte, escolhe aí as placas de som e os níveis para CW-D e CW-R-D (ponto 9.6).

Se ligar ou desligar uma placa de som com o StyXmtr a correr, ele dá por isso
em 2 segundos no máximo. Não é preciso reiniciar. As listas de escolha mostram
logo a nova situação, e a barra de estado indica durante 8 segundos qual das
suas placas foi desligada ou ligada. Se o altifalante escolhido desaparecer, o
StyXmtr continua pela predefinição do sistema e volta a ele assim que estiver
de novo presente. O microfone não tem substituto: enquanto faltar, a emissão
fica bloqueada até voltar a estar ligado. Se o desligar durante uma emissão, o
StyXmtr liberta o PTT de imediato. As restantes mudanças esperam pelo fim da
emissão.

Por baixo, em **Gravações (Recording)**, define a pasta das gravações e se
são guardadas como WAV ou MP3 (ponto 7.7). Para I/Q escolhe aí 16 ou 32 bits e
se o StyXmtr divide a gravação em partes de 1 ou 2 GB.

Em **Rádio** está no topo o **rádio** em uso com a sua ligação
(ponto 3.1).

![Definições, página Rádio, com o rádio no topo.](images/pt/settings_trx.png)

Por baixo está o grupo **Pluto**. Junta o que o StyXmtr define no próprio
aparelho, por esta ordem: correção do relógio, taxa de amostragem, potência
máxima, modo 2R2T, calibrar a receção e buffer de transmissão. Por baixo está o
grupo **StyXmtr**. O que contém atua só dentro do StyXmtr ou através da frequência
do LO que o StyXmtr dá ao Pluto. O StyXmtr guarda todos os valores destes dois
grupos para cada rádio em separado.

A **correção do relógio** ajusta o relógio de referência do Pluto. Deste único
relógio o Pluto deriva a receção, a emissão e a taxa de amostragem; se o seu
cristal se desviar, receção e emissão desviam-se em conjunto. Introduz a
correção em ppm, de −100 a +100. No QO-100, 1 ppm corresponde a cerca de
0,74 kHz na receção e 2,4 kHz na emissão. Com o Pluto ligado, o campo mostra o
que está agora no Pluto, mesmo que outro programa o tenha escrito. A linha por
baixo mostra o mesmo valor em hertz. O Pluto mantém uma correção até ficar sem
corrente, ou seja, até o desligar do USB e da fonte de alimentação.

O StyXmtr escreve um valor alterado na próxima ligação. Se o Pluto estiver
ligado, o StyXmtr volta a ligar-se brevemente para isso, nunca a meio de uma
emissão. Com a caixa **Beim Verbinden anwenden** (aplicar ao ligar), o StyXmtr
escreve o seu valor em cada ligação, incluindo 0. Assim vale sempre o seu
valor, seja qual for o programa usado antes. Se marcar a caixa enquanto o
campo mostra um valor vindo do Pluto, o StyXmtr adota exatamente esse valor. O
Pluto trabalha em hertz inteiros, por isso, depois de escrever, o campo mostra
um valor arredondado a cerca de 0,025 ppm.

Se o relógio interno se afastar mais de 100 ppm de 40 MHz, o StyXmtr não
emite, porque a frequência de emissão ficaria muito longe. Se o Pluto estiver
preso a uma referência externa, por exemplo um GPSDO, aqui vai 0. Uma correção
desajustaria a referência precisa, e a linha por baixo do campo indica-o. A
correção do relógio não é o mesmo que o offset RX. O offset RX compensa
sobretudo o desvio do LNB e só atua dentro do StyXmtr; a correção do relógio
atua no próprio Pluto. Se usar ambos, corrija primeiro o relógio e depois
determine de novo o offset RX.

A **Taxa de amostragem** define a velocidade a que o Pluto amostra, para receber
e emitir. A cascata mostra cerca de 80 % dela. Pode escolher 0,768 MS/s
(económica), 1,344 MS/s (padrão), 2,304 MS/s (larga) e 3,072 MS/s (muito larga).
Económica alivia um computador fraco ou uma ligação lenta ao Pluto. No QO-100 a
cascata deixa então de mostrar o transponder inteiro, e o LO fica numa falha
entre os faróis em vez de por baixo. Larga e muito larga mostram mais de 2 m, 70
cm e das bandas superiores. Custam bastante mais poder de cálculo, muitas vezes
demasiado no Raspberry Pi. Se estiver vazio, vale o valor da configuração. Uma
instalação nova introduz 0,768 MS/s, porque esta taxa chega completa mesmo por
uma ligação lenta. Se o Pluto estiver ligado, o StyXmtr volta a ligar-se
brevemente após uma alteração, nunca a meio de uma emissão. Se a ligação ao
Pluto não aguentar a taxa escolhida, a barra inferior mostra quanto chega de
facto. O áudio falha então e o farol não sincroniza. Nesse caso escolha uma taxa
mais baixa. Nos nossos testes, um Pluto com um adaptador de rede USB antigo numa porta de
100 Mbit só aguentou até 1,344 MS/s. Com um adaptador gigabit numa porta
gigabit, a 2,304 MS/s os dois sentidos chegaram quase por inteiro; a 3,072 MS/s
só passavam cerca de 85 % do fluxo de emissão. Se o fluxo de emissão falhar por
um instante, a nós ajudou um buffer de transmissão maior (ver mais abaixo).

O StyXmtr mede o fluxo de emissão da mesma forma. Se chegarem ao Pluto
demasiado poucas amostras de emissão, a barra de estado mostra *Emissão: o
Pluto só recebe …*. O sinal emitido falha então e alarga, mesmo que a receção
esteja limpa. Também aqui ajuda uma taxa mais baixa. No fluxo de emissão, a barra de estado
não mostra paragens curtas. De vez em quando o Pluto retém um bloco de emissão
por pouco mais de 0,2 s. O buffer de transmissão cobre isso, depois o fluxo
recupera e na frequência não falta nada. Essas paragens só aparecem no registo.
O aviso só surge quando chegam demasiado poucas amostras de emissão durante mais
de 20 s.

Se já estiver definida a taxa mais baixa de 0,768 MS/s, não há outra menor. A
barra de estado diz então que o computador ou a ligação não acompanha, e indica
quanto do computador o StyXmtr usa nesse momento. Ao passar o rato por cima
aparece também a carga de todos os programas juntos. Se o computador estiver
carregado, feche outros programas e ponha o plano de energia em alto
desempenho; um portátil, ligado à corrente. Caso contrário, a causa é a
ligação: ligue o Pluto diretamente por USB ou por uma rede mais rápida. Um
relatório de erros (capítulo 15) indica processador, memória e carga.

Segue-se a **Potência máxima**: é o que o Pluto emite a 100 % de PWR e da
potência TX-Tune, de −35 a 0 dBm. Se o campo estiver vazio, valem
0 dBm. É o limite que a via de emissão adota ao ligar e depois mantém. Se
o Pluto estiver ligado, o StyXmtr volta a ligar-se brevemente após uma
alteração, nunca a meio de uma emissão. Ao lado do campo vê que valor está em
vigor nesse momento. Uma instalação nova introduz 0 dBm. Desde a 0.7.1b10, o StyXmtr emite mais forte do que antes com a mesma potência máxima, cerca de 12 dB a 0,768 MS/s e cerca de 6 dB a 1,344 MS/s e acima. Se houver um amplificador depois do Pluto, verifique a potência antes da primeira emissão.

O **modo 2R2T** destina-se a um Pluto com dois canais de receção e dois de
emissão; de fábrica está desligado. O firmware do Pluto tem de estar em `2r2t`
(`fw_setenv mode 2r2t` e reiniciar). Com visto, *ANT RX1/RX2* e *ANT TX1/TX2*
aparecem na barra lateral acima de Band e Mode, e o StyXmtr guarda a escolha
para cada banda (pontos 5.5 e 7.2). Sem visto não há escolha: o Pluto recebe
sempre em RX1 e emite em TX1, mesmo que antes estivesse escolhido RX2 ou TX2.
A escolha guardada por banda mantém-se e volta a valer assim que marcar a
caixa. Se o Pluto estiver ligado, o StyXmtr volta a ligar-se por um instante.

Por baixo está **Calibrar a receção**. O StyXmtr mede durante cerca de meio
minuto o ganho e o ruído de fundo face ao transponder ocupado. A parabólica
tem de estar montada e os faróis têm de estar visíveis. O StyXmtr corta para
isso brevemente uma ligação existente e restabelece-a depois. Nunca emite
durante esse tempo. Com *Aplicar a medição*, o resultado vale a partir desse
momento. Dele dependem a indicação S/N, o squelch e o limite do controlo de
áudio. A medição regista também como o ruído desce para as margens do
transponder, que aí é menos sensível. Assim o S/N calcula em todo o lado contra
o ruído da frequência sintonizada, e um canal livre mostra cerca de 0 dB também
perto da margem. Se calibrou pela última vez com uma versão anterior, calibre
mais uma vez. A medição só vale para a taxa de amostragem com que calibrou. O
nível de ruído por hertz desloca-se com os filtros de outra taxa. Por isso,
se mudar a taxa de amostragem, calibre de novo. Até lá aparece por baixo do
botão um aviso com as duas taxas, e o registo indica-o ao ligar.
A medição é sempre feita no transponder do QO-100. O Airspy HF+ não o alcança com um
LNB comum, e o StyXmtr indica-o. Com um RTL-SDR só vale se o stick estiver ligado ao
LNB da sua parabólica para o QO-100.
Também funciona através da StyXmtr-Bridge. Nesse caso mede o computador junto
ao Pluto, e este PC guarda os valores e envia-os em cada ligação. Para isso,
ambos os computadores precisam pelo menos da versão 0.8.4b6.

Por baixo está o **Buffer de transmissão**, a reserva no fluxo de transmissão
para o Pluto, de 60 a 500 ms. Se a rede até ao Pluto encravar, por exemplo por
Wi-Fi, o Pluto fica sem amostras enquanto transmite. Cada falha destas abre um
pequeno buraco no sinal, e o correspondente ouve-o distorcido ou entrecortado.
No relatório de erros sobe então `tx_underflows`. Nesse caso aumente o valor,
por exemplo para 300 ms. Mais reserva significa um pouco mais de atraso ao
transmitir. Se estiver vazio, vale o valor da configuração. Se o Pluto estiver
ligado, o StyXmtr volta a ligar-se brevemente após uma alteração, nunca a meio
de uma emissão. Uma instalação nova introduz 300 ms.

O grupo StyXmtr começa com **Bandas e conversores**, com um conversor de emissão e um
de receção em MHz por banda. Um campo vazio significa: sem conversor. Para o
QO-100 é aqui que vai o oscilador do LNB, tal como está escrito no LNB,
normalmente 9750, em alguns 10000 ou 10600. Se estiver vazio, vale o valor da
configuração. Se o Pluto estiver ligado, o StyXmtr volta a ligar-se brevemente
após uma alteração, nunca a meio de uma emissão.

Se emitir no QO-100 através de um conversor elevador, introduza o oscilador dele como
conversor TX. Com entrada em 70 cm é normalmente 1968 MHz, em 2 m 2256 MHz. O Pluto
emite então em 432 ou 144 MHz, e o conversor passa o sinal para 2400 MHz. Continua a
sintonizar e a ler o downlink, e os limites de banda e a proteção do farol não mudam.
Se o campo ficar vazio, o próprio Pluto emite em 2400 MHz. O StyXmtr rejeita valores
que não levem a 2 m ou 70 cm.

Uma alteração do conversor TX deixa a potência máxima como está. Por isso, antes da
primeira emissão, verifique quanta potência a entrada do conversor precisa e suporta
e ajuste a potência máxima em conformidade. Se o conversor passar a emissão com +12 V na linha de FI, essa
tensão não pode chegar ao Pluto. A correção pelo farol só compensa a receção. Se o
oscilador do conversor estiver desviado, corrija-o com o offset TX ou com o QTOC.

A **Compensação de offset** ajuda as estações cuja receção ou emissão está
desviada de um valor fixo, como no SDR Console. O **Offset RX** e o **Offset
TX** introduzem-se em Hz, cada um com a sua caixa, de −100000 a +100000 Hz. O
offset RX desloca tudo o que é recebido: se a baliza aparecer 500 Hz abaixo,
introduza +500. Desmodulador, espetro, cascata e baliza deslocam-se juntos, e no
QO-100 continua a ver-se todo o transponder. O StyXmtr emite deslocado do offset
TX: se o seu sinal chegar 300 Hz acima, introduza −300. O offset TX aplica-se
de imediato. Para o offset RX, o StyXmtr volta a ligar-se brevemente se o Pluto
estiver ligado.

Para o sinal há uma regra simples: use o **Desvio** que a área de sincronização
do farol mostra (ponto 8.1) com o mesmo sinal. Se mostrar −23000 Hz, introduza
−23000. Se o campo já tiver um offset RX, some-lhe o desvio mostrado.

No QO-100, o StyXmtr coloca o LO de receção 25 kHz abaixo do transponder. Assim
o pico de contínua do Pluto fica fora da banda. Se o LNB derivar durante o uso,
a banda desliza dentro da janela amostrada. A 1,344 MS/s restam só 12,6 kHz de
reserva em cima; para lá disso já não alcança o limite superior da banda. Por
isso o StyXmtr faz o LO de receção acompanhar sozinho. Quando o farol
sincronizado mostra durante 3 s que restam menos de 3 kHz de reserva em cima ou
em baixo, o StyXmtr volta a fixar o LO, uma vez. Ouve uma curta interrupção, o
farol continua sincronizado e o registo indica o LO antigo e o novo. Enquanto
emite, enquanto corre o QTOC ou uma gravação I/Q, o StyXmtr espera. O seu offset
RX fica como está.

Por baixo está a **Correção pela baliza**, ligada de fábrica. O StyXmtr mede a
baliza e compensa com ela a deriva do LNB na receção e na cascata. Se o Pluto e
o LNB estiverem sincronizados com uma referência GPS, não precisa dela. Sem a
marca, um bloqueio errado na baliza, por exemplo por interferências ou baliza
fraca, já não consegue deslocar a frequência de receção. A medição continua: o
Beacon sync mostra o desvio com a nota «correção desligada», o S-meter mantém a
baliza como referência S9 e a baliza MM continua a funcionar. A marca aplica-se
de imediato e só ao rádio escolhido. Em vez de «sincronizado», o farol mostra
então «Correção desativada», com um ponto cinzento.

Por baixo está **Nível sem farol**. Em 2 m, 70 cm, 23 cm e 13 cm não há farol
que sirva de referência. Aí vale S9 = −93 dBm segundo a Recomendação R.1 da
IARU Região 1. O StyXmtr estima o nível de entrada a partir do ganho de RF e
de um valor nominal do Pluto. Esse valor nominal não foi medido, e cada Pluto
desvia-se um pouco. Se tiver um sinal de nível conhecido, ajuste aqui a
indicação em dB: se o StyXmtr mostrar pouco demais, aumente o valor; caso
contrário, diminua-o. A correção aplica-se de imediato, de −30 a +30 dB.

No fim da página está o grupo **Para todos os rádios**. O que contém vale para
todos os rádios: computadores pouco potentes, indicativo, temporizador PTT, desvio
FM e FreeDV. O desvio FM é explicado no ponto 5.5.

**Computadores pouco potentes** tem um só botão, **Preset**. Destina-se a
computadores que o StyXmtr leva ao limite, por exemplo um portátil antigo. Um
clique põe tudo na menor carga de cálculo: taxa de amostragem 0,768 MS/s,
Resolution coarse, todos os Memory-Receiver desligados, tal como QTOC-Decode,
Transcription, CW Decoder, HamDRM, ALT-Modem e Mic NR. O Mic NR só se desliga no
AF-Set escolhido. O buffer de emissão passa a 500 ms. Isso não poupa cálculo, mas
dá a um computador lento reserva contra falhas na emissão; em troca, o seu sinal
chega aos outros um pouco mais tarde. Como a taxa de amostragem muda, o StyXmtr
volta a ligar por instantes. Os Memory-Receiver mantêm a frequência e as
definições; um clique em MR1 a MR8 volta a ligá-los. Não há botão para voltar
atrás. O que quiser recuperar, acerte de novo à mão. O preset não mexe no modo,
para não interferir num QSO em curso. O RADE precisa, no entanto, de capacidade de
cálculo adicional.

**Indicativo** é o seu próprio indicativo, de 3 a 10 caracteres entre letras,
algarismos, / e -. O QTOC envia-o no sinal de medida (secção 7.1). Se o campo
ficar vazio, o StyXmtr usa o indicativo registado, que aparece então a cinzento
no campo.

Segue-se o **temporizador PTT**, de 0 a 15 minutos, 5 de fábrica. É o máximo
que o StyXmtr emite seguido, seja quem for que acione o PTT: o botão, a tecla
**^**, VOX, pedal, MIDI, a consola, rigctld ou o Tune. Depois volta à receção,
e o toque ou pisadela seguinte emite de novo. A barra **PTT** nos instrumentos
mostra o tempo restante. Com 0 o temporizador PTT fica desligado. O StyXmtr
deixa então de vigiar o tempo de emissão e a responsabilidade é sua. Uma
alteração aplica-se de imediato, sem voltar a ligar ao Pluto, também a uma
emissão em curso.

Mesmo em baixo está **FreeDV**. De fábrica, o RADE e o RADE V2 ficam no
segmento DIGI do plano de banda, de 10489,580 a 10489,650 MHz. Se o VFO sair
dele, o StyXmtr muda para USB. Marque *FreeDV em todo o transponder NB* e vale
todo o transponder de banda estreita, de 10489,500 a 10490,000 MHz. Só fora
dele passa a USB. Além disso, a mudança para RADE ou RADE V2 deixa de saltar
para a frequência de chamada 10489,640 MHz; a frequência mantém-se.

**Controlo IO** destina-se a relés USB. O StyXmtr conhece dois tipos: módulos com chip
CH340, por exemplo o LCUS-1, o LCUS-2 ou o LCUS-4, e placas com um ATtiny45 (TINY45).
Pode ligar vários módulos ao mesmo tempo, também dos dois tipos. Cada relé comuta um
amplificador ou um sequenciador, segue a ligação ao Pluto ou pertence a um botão da
janela principal.

Todos os módulos estão numa tabela, com uma linha por relé. Ao abrir a página e com
*Procurar*, o StyXmtr vê o que está ligado ao USB e a tabela cresce com isso. Nada
fica ativo por essa razão; é o utilizador que o faz com a marca em *Ativo*. Afinal, um
CH340 também pode estar num manipulador CW.

- **Tipo** e **Porta** dizem de que módulo se trata: no CH340 a porta, por exemplo
  `COM7`; no TINY45 o número de série de cinco caracteres. Se lá estiver «falta», um
  módulo ativo não está ligado neste momento.
- **Número** é a quantidade de relés do módulo: 1, 2, 4 ou 8. O TINY45 indica-a ele
  próprio.
- **Evento** e **Atraso** ajustam-se para cada relé em separado. Vários relés podem
  ter o mesmo evento.

Se um módulo não estiver na lista por ter outro chip, escreva a porta por baixo da
tabela e clique em *Adicionar*. Para o evento pode escolher:

- **PTT**: o relé fecha para transmitir. O atraso é o tempo do fecho até à potência, de
  30 a 2000 ms. Se o seu amplificador demorar mais a comutar, ponha aqui um valor maior.
  Menos de 30 ms não é possível, o contacto precisa desse tempo.
- **CONNECT**: o relé fecha assim que o StyXmtr está ligado ao Pluto e abre ao desligar.
  Serve, por exemplo, para ligar a alimentação do amplificador. O atraso é o tempo da
  ligação até ao fecho, de 0 a 60000 ms.
- **GPO 1** a **GPO 8**: o relé segue o botão com esse nome. Assim comuta, por
  exemplo, uma antena ou liga o pré-amplificador. O atraso é o tempo desde o clique
  até ao atracamento, de 0 a 60000 ms. Ao desligar, o relé solta logo. Se der o mesmo
  GPO a vários relés, um botão comuta-os todos juntos.

*Testar* fecha os relés deste módulo meio segundo sem transmitir. Assim descobre
também que módulo está em que porta; para isso a marca em *Ativo* não é necessária. O
teste deixa de fora os relés em uso: os CONNECT enquanto o Pluto está ligado e os de
um GPO ligado.

![Definições, página Controlo IO.](images/pt/settings_ptt.png)

Ao transmitir, o relé fecha primeiro e a potência só chega depois do seu atraso. Se
vários relés PTT tiverem tempos diferentes, também em módulos diferentes, fecha
primeiro o do mais longo e a potência espera por todos. Com 200 e 50 ms, o segundo
fecha 150 ms depois do primeiro. Se largar o PTT antes disso, os relés abrem e não sai
potência. Ao largar, o Pluto fica primeiro em silêncio e depois abrem todos os relés
PTT. Assim o contacto nunca comuta com RF. O firmware PlutoDVB2 continua a comutar a
sua própria saída PTT pela potência. Em rede vale uma lista própria, veja o parágrafo
seguinte. Se mudar algo nos relés, o StyXmtr volta a ligar e os relés CONNECT abrem por
um instante. Os GPO ligados desligam-se. Se ao ligar faltar um módulo com relés
CONNECT, o StyXmtr tenta de novo a cada cinco segundos e os outros módulos não esperam
por ele. Se faltar um módulo com relés PTT, o StyXmtr não transmite. Se o StyXmtr
falhar, os relés fechados ficam fechados até desligar o módulo do USB. O próprio Pluto
fica então em silêncio. Em Linux o utilizador tem de pertencer ao grupo `dialout`; no
Raspberry Pi já é assim de origem.

Em rede (*Pluto através da StyXmtr-Bridge*, secção 3.1) o serviço comuta os relés do seu
próprio computador, por exemplo o Raspberry Pi junto à parabólica. A página Controlo
IO mostra então uma lista própria com os módulos desse computador. Fica ao lado da
lista deste PC, e ambas ficam guardadas. *Procurar* pergunta ao serviço, por isso tem
de estar ligado. Introduza uma porta à mão tal como o computador do serviço a chama,
em Linux por exemplo `/dev/ttyUSB0`. Também em rede um relé segue PTT, CONNECT ou um
botão GPO. Os botões GPO comutam então só os módulos do computador do serviço, e os
módulos deste PC ficam em repouso. Quando a ligação ao serviço termina, todos os relés
aí soltam, também os de um GPO. *Testar* atraca o relé do serviço durante
0,5 s, e para isso o módulo precisa de *Ativo* marcado. Tudo isto só funciona com a
StyXmtr-Bridge; o serviço do LogRunner não conhece os relés.

Os botões dos GPO estão no grupo **GPO**, dois por linha. De fábrica o StyXmtr não o
mostra. Escolha-o em **Aparência**, na ordem da coluna esquerda ou direita, ou em
**User-Btn** para uma das colunas dessa área. Ambas as coisas só são possíveis num
layout próprio, não nos três layouts padrão. Um clique liga, a moldura azul mostra-o,
o clique seguinte desliga. Um botão sem relé fica cinzento.

Os GPO funcionam também sem ligação ao Pluto e continuam ligados quando o StyXmtr
volta a ligar. No arranque estão sempre todos desligados, e ao sair do programa os
seus relés soltam. Se um relé não se deixar comutar, o botão desliga-se de novo e a
barra de estado em baixo indica o motivo.

As placas **TINY45** aparecem no PC como dispositivo USB «USBRelay1», «USBRelay2»,
«USBRelay4» ou «USBRelay8» e não precisam de porta série. Sabem fazer uma coisa que o
CH340 não consegue: indicam que relés atracaram. O StyXmtr verifica-o depois de
comutar. Se um relé PTT ficar aberto, a potência não chega e o StyXmtr mostra o erro.
*Testar* também lê o estado. Em Linux o utilizador precisa de acesso a `/dev/hidraw*`.
A regra udev para isso é criada pelo `install.sh`, por isso no Raspberry Pi funciona
de origem. Se em *Porta* estiver «ilegível», falta normalmente esse acesso.

Mais uma nota sobre vários CH340 em Linux: nomes como `/dev/ttyUSB0` e `/dev/ttyUSB1`
podem ficar trocados depois de um reinício. Comutaria então o módulo errado. Nesse
caso escreva por baixo da tabela os nomes fixos de `/dev/serial/by-path/` e deixe sem
marca as linhas com `ttyUSB`.

Por baixo vem o **pedal**. Liga-se a um adaptador USB-série com chip FTDI e
comuta para emissão como o botão PTT, também em rede (RemoteRig). O PC só
consegue ler as entradas CTS, DSR e DCD. RTS e DTR são saídas e o StyXmtr
mantém ambas em «ativo». Assim o pedal traz a sua própria tensão: liga RTS a
CTS (DB9: pinos 7 e 8) ou DTR a DSR (pinos 4 e 6). Com um cabo FTDI de nível
TTL, o pedal leva simplesmente CTS à massa. Marque *PTT por pedal* e escolha a
entrada em *Linha*. *Automática* usa o único adaptador FTDI ligado; caso
contrário, escolha ou escreva a porta (Windows `COM5`, Linux `/dev/ttyUSB1`,
macOS `/dev/cu.usbserial-…`).

*Manter* emite enquanto o pé estiver no pedal. *Fixo* alterna entre emissão e
receção a cada pressão. Em ambos os casos, a emissão termina o mais tardar com o temporizador PTT em *Rádio* (de fábrica 5 minutos). Para um interruptor
normalmente fechado, marque *Inverter*. A linha por baixo mostra em direto se
o pedal está aberto ou premido, para verificar a cablagem sem Pluto. Se o pé
já estiver no pedal no arranque ou ao ligar o adaptador, o StyXmtr só emite
depois de o soltar uma vez. Se desligar o adaptador, o StyXmtr volta de
imediato à receção.

Em **Marcas de freq.** está a tabela das marcas verdes por cima da cascata. Cada
linha tem uma caixa em **Ecrã**, a **Frequência** em kHz, **Modo**, **Filtro** e **NR**,
a **Marca**, ou
seja, a palavra curta por cima da cascata, e uma **Descrição** para o texto que
aparece sob o rato. Pode alterar todos os valores, também os das cinco linhas
predefinidas. **Adicionar** cria uma linha sua, com a frequência em que está o
VFO. Assim que lhe der uma marca, aparece por cima da cascata. Um clique na marca
define também o que escolher em **Modo**, **Filtro** e **NR**. Com «–» a
definição fica como está. Em USB-D, LSB-D, CW-D, CW-R-D e RADE, o StyXmtr regula
ele próprio o filtro e a NR, e os dois campos ficam a cinzento. O botão **Apagar**
retira uma linha. **Valores padrão** repõe as cinco linhas predefinidas, as suas
ficam. A
tabela vale para todos os layouts.

Em **User-Btn** compõe a área por trás do botão **User-Btn**. O botão fica na fila de painéis 2, entre Tune e Voice-Keyer, e abre uma área com colunas lado a lado. Em **Número de colunas** define quantas são, de uma a cinco; de fábrica três. Normalmente as colunas dividem a largura por igual. Se marcar **Os controlos mantêm a sua largura padrão**, cada coluna fica tão larga como a coluna direita, e com um recetor Memory tão larga como a esquerda. As colunas ficam então ao centro, com o mesmo espaço livre à esquerda e à direita. Cada coluna tem três posições, umas por baixo das outras. Para cada posição escolhe um dos grupos que também podem estar na coluna esquerda ou direita, por exemplo VFO, Audio ou Transmit, ou um único recetor Memory. Com **–** uma posição fica vazia e os grupos de baixo sobem. Numa coluna cada grupo aparece só uma vez: se escolher um que já lá está, as duas posições trocam. Já o mesmo grupo pode aparecer em várias colunas e ao mesmo tempo numa coluna lateral; todos mostram o mesmo. Os recetores Memory não aparecem na lista como grupo inteiro, mas um a um: **Recetor Memory MR1**, **MR2** e assim por diante, tantos quantos indicar **Número de recetores Memory** em Aparência. Com 4 encontra de MR1 a MR4. Um recetor mostra na área User o mesmo que na sua coluna e funciona da mesma forma. Uma coluna que oculte guarda a sua escolha para mais tarde. De fábrica, Receção, Transmit e Audio ficam lado a lado, um grupo por coluna. Cada disposição guarda a sua própria escolha e a caixa.

Em **Botões do grupo GPO** dá nomes próprios aos oito botões GPO, por exemplo «Antena 2 m». Se deixar um campo vazio, o botão continua a chamar-se GPO 1 a GPO 8. Os nomes valem para todos os layouts. O relé que um botão comuta define-se em **Controlo IO**.

Em **StyXmtr-Reporter** decide se o StyXmtr publica na internet a sua frequência
de receção no QO-100 e se os indicativos de outras estações aparecem por cima da
cascata. De fábrica, ambas as coisas estão desligadas. **Mostrar a lista** abre a
janela com todas as estações (secção 9.10).

Em **Interfaces** liga a saída rigctld, o servidor TCI e a partilha com o
LogRunner, com endereço e chave para copiar. **MIDI** configura um controlador MIDI
(secção 9.4), **Consola** a Logitech MX Creative Console sem o Logi Options+
(secção 9.5.1). **Registo** mostra o estado e o campo para a
chave.

**Sobre** mostra a versão, as pastas de dados e os componentes incluídos.
Aqui também procura uma versão nova e a transfere (secção 2.4).

**Relatório de erros** reúne tudo o que o autor precisa para encontrar uma
avaria (capítulo 15).


## 11. Registo

O StyXmtr é gratuito. Uma **beta** funciona 90 dias a partir da sua
compilação e não precisa de registo. 14 dias antes do fim lembra-o, e depois
só arranca com o aviso da nova versão.

Uma **versão completa** funciona 30 dias sem registo. Depois precisa de uma
chave. Regista-se com o seu indicativo e endereço de e-mail no sítio web e
recebe uma chave que começa por `PT1-`. Introduza-a na janela de arranque ou
em *Definições > Registo*. O mais simples é copiá-la do e-mail e colá-la no
campo com Ctrl+V ou com o botão direito do rato (*Colar*). O StyXmtr retira
sozinho os espaços e quebras de linha do e-mail. A chave não expira, e o StyXmtr verifica-a sem
internet. Uma chave do LogRunner (`LR1-`) não serve aqui, o StyXmtr precisa
da sua.

O registo não custa nada e não o obriga a nada. Só o usamos para saber quem
utiliza o StyXmtr. É o que diz também o topo da página *Registo*.

Por baixo do botão *Registar (site)* fica a secção **Apoio**. Se o StyXmtr lhe
facilita a operação, um café virtual é sempre bem-vindo. Os botões *Oferecer um
café (Ko-fi)* e *Apoiar via PayPal* abrem a página no navegador, e por baixo
aparecem os dois endereços por extenso.


## 12. Ferramentas

### 12.1 Calibrar na linha de comandos

`styxmtr-calibrate` faz a mesma medição que *Calibrar a receção*, por exemplo
para o Pi junto à parabólica. Nunca emite.

```
styxmtr-calibrate --config <ficheiro.json>
```

Sem `--apply` apenas mostra. Com `--apply` escreve o ganho e o ruído de fundo
no ficheiro indicado. Feche antes o StyXmtr, para que o Pluto fique livre.

### 12.2 A StyXmtr-Bridge

`styxmtr-service --net` é a StyXmtr-Bridge para o Pi junto à parabólica,
como no ponto 2.3. Fala o mesmo protocolo de linha que o serviço do
LogRunner.


## 13. Linha de comandos

| Opção | Efeito |
|---|---|
| `--config <ficheiro>` | configuração própria em vez da do LogRunner |
| `--uri <uri>` | calcular diretamente neste equipamento |
| `--remote <host[:porta]>` e `--token <t>` | ligar a uma StyXmtr-Bridge |
| `--no-tx` | bloquear a emissão |
| `--rigctld`, `--rigctld-port <n>` | ligar a saída rigctld |
| `--tci`, `--tci-port <n>` | ligar o servidor TCI (porta 50001 ou a indicada) |
| `--share`, `--share-port <n>`, `--share-lan` | partilhar com o LogRunner; com `--share-lan` também na rede e não só no mesmo PC |
| `--muted`, `--no-audio` | arrancar sem som, ou sem áudio nenhum |
| `--version` | mostrar a versão |
| `--diagnose` | escrever o relatório de erros num ficheiro e abri-lo, sem interface (capítulo 15) |


## 14. Quando algo não funciona

**«libiio nicht gefunden» (libiio não encontrada)**: no Windows e no Mac, a
libiio faz parte do StyXmtr. Se faltar, a instalação está incompleta:
reinstale o StyXmtr. No Pi falta o pacote `libiio0`.

**O Pluto não abre**: verifique o endereço em *Definições > Rádio*. Se o LogRunner ou um serviço já tiver o Pluto, ele está ocupado.

**No Mac, o StyXmtr não encontra o Pluto**: permita a rede local em
*Definições do Sistema > Privacidade e segurança* (ponto 2.2).

**«Emissão bloqueada»**: arrancou o StyXmtr com `--no-tx`.

**Não é possível emitir CW, AM ou FM no QO-100**: é intencional, veja o
capítulo 7.
Com um programa de CW pode emitir em CW-D ou CW-R-D também no QO-100
(ponto 9.6).

**Não é possível escolher a unidade S, dBm ou dBµV**: no QO-100 o farol ainda não
está sincronizado. Numa banda direta a frequência está abaixo de 144 MHz, onde
não existe uma referência definida para S9.

**O HamDRM não encontra nenhuma imagem**: verifique se está em USB e se NR e Auto
notch estão desligados. Se restarem falhas, o REQ Missing ajuda (secção 7.8).

**«Port … ist auf diesem PC belegt»** ou **«Port … nicht frei»** (porta
ocupada) na saída rigctld, no servidor TCI ou na partilha: outro programa já usa a porta, por
exemplo um LogRunner em execução.

**Sem som**: verifique em *Definições > Áudio* que altifalante está
escolhido e se o AF Mute está ligado.

**A consola continua «não encontrado»**: no Pi talvez falte a regra udev.
Volte a executar o script de instalação. O dialpad tem de estar emparelhado
nas definições Bluetooth do sistema e no canal deste computador (tecla
Easy-Switch). No Windows e no macOS, caso contrário, um aviso diz que o Logi
Options+ está ativo (secção 9.5.1).

**O dialpad não abre no Mac**: por Bluetooth o dialpad apresenta-se também
como rato. O macOS só entrega esses dispositivos com a autorização
*Monitorização de entrada*. O StyXmtr pede-a na primeira tentativa. Ative o
StyXmtr em *Definições do Sistema > Privacidade e segurança > Monitorização
de entrada* e reinicie o StyXmtr. Depois de cada atualização o macOS volta a
perguntar. O keypad com cabo USB não precisa da autorização.

**O keypad mostra imagens do Logi Options+**: então o Options+ continua ativo
e pinta por cima das imagens do StyXmtr. Pare-o com o botão da página
*Consola*.

**Falhas no áudio ou buracos no sinal emitido**: a barra de estado conta os
blocos perdidos e as falhas. Se os números subirem, ligue o computador e o
Pluto à rede por cabo em vez de Wi-Fi. Se a barra inferior indicar *O Pluto só
entrega …* ou *Emissão: o Pluto só recebe …*, a ligação não acompanha a taxa
de amostragem (capítulo 10, taxa de amostragem).

Também pode verificar o caminho até ao Pluto sem o StyXmtr. Três coisas
denunciam com mais frequência um adaptador de rede inadequado:

- **Velocidade da ligação.** Muitos adaptadores de rede USB só ligam a
  100 Mbit/s. No dia a dia não se nota. O StyXmtr transfere 4 bytes
  por amostra em cada sentido. A 0,768 MS/s são cerca de 3,1 MB/s
  (25 Mbit/s), a 1,344 MS/s cerca de 5,4 MB/s (43 Mbit/s), a 2,304 MS/s
  cerca de 9,2 MB/s (74 Mbit/s) e a 3,072 MS/s cerca de 12,3 MB/s
  (98 Mbit/s). Isto vai para o Pluto e outro tanto volta, mais um pouco para
  o protocolo de rede. O cabo leva os dois sentidos em separado, por isso os
  100 Mbit/s valem para cada sentido. No papel chega até 2,304 MS/s, mas não
  para 3,072 MS/s. No Windows, o PowerShell mostra a velocidade de cada
  adaptador:

  ```
  Get-NetAdapter | Format-Table Name, InterfaceDescription, LinkSpeed
  ```

  No Linux e no Pi, `ethtool eth0` (ajuste o nome do adaptador) mostra a
  linha `Speed`; no Mac, veja em *Definições do Sistema > Rede > Detalhes >
  Hardware*.

- **Tempo de resposta irregular.** Um ping durante um minuto mostra se os
  pacotes chegam de forma regular. Indique o endereço do seu Pluto:

  ```
  ping -n 60 -l 1400 192.168.2.1
  ```

  No Mac e no Linux é `ping -c 60 -s 1400 192.168.2.1`. Por cabo, os tempos
  ficam normalmente abaixo de 2 ms. Picos isolados acima de 20 ms ou pacotes
  perdidos condizem com falhas a cada segundo. Em Wi-Fi esses picos são
  normais; por isso o Pluto deve ficar no cabo.

- **Poupança de energia no adaptador.** Nas propriedades do adaptador
  (Windows: *Gestor de dispositivos > Placas de rede > Propriedades >
  Avançadas*), desligue *Energy Efficient Ethernet* ou *Green Ethernet*. Em
  *Gestão de energia*, retire o visto em «Permitir que o computador desligue
  este dispositivo». No Windows, a suspensão seletiva de USB nas opções de
  energia também conta. Estas funções adormecem o adaptador em pausas
  curtas, e acordá-lo custa exatamente os milissegundos que faltam ao fluxo
  de emissão.

Se nada disto ajudar, escolha uma taxa de amostragem mais baixa. A
0,768 MS/s o StyXmtr funciona mesmo com uma ligação lenta.


## 15. Enviar um relatório de erros

Se nada no capítulo 14 ajudar, escreva um e-mail ao autor. Para que ele
encontre a avaria depressa, o StyXmtr prepara tudo o que é preciso como texto.

Abra *Definições > Relatório de erros*. O StyXmtr junta o relatório em poucos
segundos: sistema e gráficos, ligação e Pluto, som, MIDI, interfaces, a
configuração, as suas definições e as últimas 300 linhas do registo. *Copiar
para a área de transferência* copia-o, e o utilizador cola-o no e-mail.
Acrescente em poucas frases o que fez e o que aconteceu a seguir. Se preferir
anexar um ficheiro, *Guardar como ficheiro* grava o relatório como
`StyXmtr-Diagnose.txt` na pasta `StyXmtr` da sua pasta pessoal.

Em *Sistema* o relatório diz também em que computador corre o StyXmtr:
processador, núcleos de CPU e threads, memória e, no Windows, o plano de energia.
Acrescenta quanto do computador o StyXmtr usou: no último minuto, como valor
mais alto em 5 segundos dos últimos 10 minutos, e desde o arranque. As
percentagens contam como no Gestor de tarefas, sobre o computador inteiro. Ao
lado fica a carga de todos os programas juntos. Se o áudio falha ou o StyXmtr
avisa que o Pluto entrega pouco, isto mostra se o computador não acompanha. O
pico continua lá mesmo quando já está a receber de novo depois de emitir.

Chaves, tokens e palavras-passe não aparecem no relatório. O seu indicativo e
o endereço do Pluto aparecem, porque sem eles uma avaria de ligação é difícil
de seguir. Vê o texto completo antes de o enviar.

**Se o StyXmtr nem sequer arrancar**, não chega às definições. Para isso há
um segundo caminho:

- Windows: *StyXmtr Relatório de erros* no menu Iniciar
- Raspberry Pi: *StyXmtr Fehlerbericht* no menu, em Hamradio
- Mac: no Terminal, `/Applications/StyXmtr.app/Contents/MacOS/StyXmtr --diagnose`

Assim o mesmo relatório vai, sem interface, para o ficheiro
`StyXmtr-Diagnose.txt`, que abre no editor de texto. O StyXmtr também vê o
que está ligado por USB e consulta o último endereço do Pluto usado.

O StyXmtr grava ainda o seu registo no ficheiro `StyXmtr.log`, na mesma pasta.
Passando de 1 MB, é posto de lado como `StyXmtr.log.1`.

## 16. Anexo: o procedimento QTOC

O QTOC está documentado abertamente. Com os dados deste capítulo pode construir
o seu próprio emissor e recetor QTOC que funcione com o StyXmtr. Os valores vêm
do código-fonte (`src/dsp/pskcal.cpp`). Um teste volta a calcular os valores de
verificação do fim em cada compilação.

O QTOC é livre. Qualquer pessoa o pode reproduzir sem pedir autorização, também
nos seus próprios programas. O código-fonte do StyXmtr está público em
github.com/DL1EGL/StyXmtr. Além de `src/dsp/pskcal.cpp` encontra lá um pequeno
programa de referência em Python, `tools/qtoc_reference.py` (secção 16.8).

### 16.1 Visão geral

| Grandeza | Valor |
|---|---|
| Modulação | BPSK, espalhamento por sequência direta, uma passagem do código por símbolo |
| Taxa de chips | 1000 chips/s (duração do chip Tc = 1 ms) |
| Código de espalhamento | sequência m, 31 chips |
| Duração do símbolo (período) | 31 ms, cerca de 32,26 símbolos/s |
| Forma do impulso | raiz de cosseno elevado, roll-off 0,5, ±4 chips |
| Subportadora | 1500 Hz no sinal de áudio |
| Largura de banda ocupada | 1500 Hz, de 750 a 2250 Hz acima da frequência de emissão (USB) |
| Trama | 141 períodos = 4371 chips, com subida e descida do filtro 4379 chips = 4,379 s |
| Uma passagem | uma trama; depois o emissor fica 1 s em transmissão sem sinal |

O StyXmtr emite o sinal de áudio em USB-D, ou seja sem equalizador nem
compressor, na frequência ajustada dentro da parte SSB do QO-100 ou na faixa para
modos digitais (uplink de 2400,080 a 2400,150 MHz, até 2700 Hz de largura de
banda). Em LSB-D fica espelhado por baixo. Um recetor não precisa de saber nada
sobre o nível nem sobre a fase da portadora; o procedimento foi pensado para
isso.

### 16.2 O código de espalhamento

O código é a sequência m do polinómio x⁵ + x³ + 1, gerada por um registo de
deslocamento de 5 bits que começa com tudo a uns. Cada passo entrega o bit mais
baixo. Um 1 passa a chip −1, um 0 a chip +1:

```
state = 0b11111                       # 5 bits
for i in 0..30:
    bit     = state & 1
    chip[i] = -1 if bit else +1
    fb      = (state ^ (state >> 3)) & 1
    state   = (state >> 1) | (fb << 4)
```

Resulta (+ para +1, − para −1) `-----++--+-++-++++-+-+---+--+++`. A
autocorrelação cíclica vale 31 com deslocamento 0 e −1 em todos os outros. Cada
período da trama começa pelo chip 0.

### 16.3 A trama

Cada período k leva um sinal s[k], +1 ou −1. Os 31 chips do período são
multiplicados por ele. A trama tem três partes:

| Períodos | Parte | Sinal |
|---|---|---|
| 0 a 47 | preâmbulo | todos +1 |
| 48 a 60 | sincronismo | s[k] = s[k−1] · d, com d do Barker 13 negado: − − − − − + + − − + − + − |
| 61 a 140 | carga útil, 80 bits | s[k] = s[k−1] · (bit 1 dá −1, bit 0 dá +1) |

O sincronismo e a carga útil são portanto codificados de forma diferencial: um
1 inverte o sinal, um 0 mantém-no. Assim uma fase de portadora desconhecida não
incomoda. O preâmbulo termina em +1, por isso os períodos de sincronismo 48 a
60 levam `-+-+---+--++-`. O primeiro bit da carga útil refere-se ao último
período de sincronismo (−1).

### 16.4 A carga útil

Os 80 bits saem com o bit mais significativo primeiro:

| Bits | Conteúdo |
|---|---|
| 0 a 59 | indicativo, 10 caracteres de 6 bits |
| 60 a 63 | número da passagem 0 a 15 |
| 64 a 79 | CRC-16/CCITT-FALSE sobre os bits 0 a 63 |

O alfabeto: 0 é o espaço e preenche indicativos curtos, 1 a 26 são A a Z, 27 a
36 os algarismos 0 a 9, 37 é «/» e 38 é «-». Os valores 39 a 63 não ocorrem;
nesse caso o recetor descarta a trama. Antes de emitir, o indicativo passa a
maiúsculas, todos os outros caracteres caem e corta-se aos 10 caracteres. Na
leitura retiram-se os espaços do fim.

O número da passagem distingue passagens sucessivas da mesma estação. O StyXmtr
incrementa-o em cada passagem; depois de 15 vem 0.

Para a soma de verificação, os bits 0 a 63 são agrupados em 8 bytes, com o bit
mais significativo primeiro. CRC-16/CCITT-FALSE significa: polinómio 0x1021,
valor inicial 0xFFFF, sem reflexão de bits, sem XOR final. Os 16 bits seguem
também com o mais significativo primeiro.

Um exemplo: «DL1EGL» dá os valores de carácter 4, 12, 28, 5, 7, 12 e quatro
vezes 0 como enchimento. Com o número de passagem 3 e a soma de verificação, são
os 80 bits de 16.7.

### 16.5 A forma de onda

Cada chip é formatado com um impulso de raiz de cosseno elevado (roll-off 0,5),
cortado a ±4 chips e levado a um pico de 1. O chip 0 do primeiro período fica
4 chips depois da primeira amostra. O sinal em banda base x(t) é multiplicado
por um cosseno de 1500 Hz cuja fase é 0 na primeira amostra:

```
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(t) otherwise  = (sin(pi t (1-b)) + 4 b t cos(pi t (1+b))) / (pi t (1 - (4 b t)^2))
p(t)            = h(t) / h(0)  for |t| <= 4,  else 0        (t in chips, b = 0.5)

x(t)  = sum over i = 0..4370 of  s[i div 31] * chip[i mod 31] * p(t/Tc - 4 - i)
a(t)  = x(t) * cos(2 pi * 1500 Hz * t)                     (Tc = 1 ms, t = 0 at sample 0)
```

No fim, o StyXmtr leva o resultado a um pico de 1. A taxa de amostragem é livre.
O Tune-PWR define o nível de emissão.

### 16.6 Receber

O modo de funcionamento de um recetor é livre. É assim que o StyXmtr faz, e é
fácil de reproduzir:

1. Misturar a receção (no QO-100 depois da correção pela baliza) da
   frequência de emissão mais 1500 Hz para 0 Hz e dizimar para cerca de 4 kHz.
   Um período tem então 124 amostras.
2. Procura grosseira: correlacionar ciclicamente blocos de 31 ms com o código
   (por FFT), para hipóteses de frequência espaçadas de 16 Hz. As magnitudes
   somadas sobre 48 blocos dão a fase do código e a frequência.
3. Desespalhar período a período nessa fase do código. Obtém-se um valor
   complexo z[k] por período.
4. Decidir de forma diferencial: Re(z[k] · conj(z[k−1])) < 0 significa bit 1.
   O preâmbulo e a palavra de sincronismo fixam o início da trama.
5. Frequência fina: o preâmbulo desespalhado é uma portadora pura. A sua
   rotação de período para período dá a frequência com frações de hertz.
6. Ler os 80 bits da carga útil e verificar a soma de verificação.

O QTOC procura o próprio eco numa largura de ±5 kHz, o QTOC-Decode tramas
alheias em ±3 kHz. Como o sinal está espalhado, na cascata fica cerca de 17 dB
abaixo de uma portadora com a mesma potência. A correlação sobre a trama inteira
recupera essa energia.

Os passos 4 e 5 também podem trocar de lugar. O quadrado de z[k] · conj(z[k−1])
já não depende dos dados e dá a rotação antes de qualquer decisão. É assim que
faz o programa de referência. Importa porque um resto de 8 Hz já roda a fase 90°
de um período para o seguinte.

Em vez de dados I/Q serve também o áudio de um recetor SSB comum em USB. A trama
fica então a 1500 Hz na banda de áudio, e o passo 1 leva esses 1500 Hz para 0
Hz. Para a frequência de emissão da outra estação, subtraia 1500 Hz ao centro do
sinal; em LSB, some 1500 Hz. É assim que o QTOC-Decode coloca a sua marca no VFO
da outra estação.

### 16.7 Valores de verificação

Com estes valores pode verificar o seu próprio codificador:

```
code (31 chips)                -----++--+-++-++++-+-+---+--+++
sync, period signs 48..60      -+-+---+--++-
CRC-16/CCITT-FALSE("123456789") 0x29B1
payload "DL1EGL", run 3        10C7051CC00000032C6C
  as bytes                     10 C7 05 1C C0 00 00 03 | CRC 2C 6C
audio "DL1EGL", run 3, 8000 Hz 35032 samples, sum of squares 8505.0258
  samples 4000..4005           -0.778686 -0.327081 0.617219 0.787136 0.000000 -0.696550
```

As amostras são as do áudio depois de normalizado para um pico de 1 (secção
16.5). Verificam de uma vez a forma do impulso, a posição no tempo e a
subportadora.

### 16.8 O programa de referência

`tools/qtoc_reference.py` é um pequeno codificador e descodificador em Python
que só precisa de numpy. Escrevemo-lo apenas a partir deste capítulo, sem
nenhuma parte do StyXmtr. Gera amostra a amostra o mesmo sinal que o StyXmtr, e
um teste verifica isso em cada compilação.

```
python qtoc_reference.py encode DL1EGL 3 qtoc.wav --rate 48000
python qtoc_reference.py decode gravacao.wav
python qtoc_reference.py selftest
```

`encode` escreve uma trama num ficheiro WAV. Injetada num emissor SSB em USB, é
uma trama QTOC na frequência ajustada. Emita apenas nas gamas de 16.1.

`decode` lê o áudio de um recetor SSB em USB: um ficheiro WAV mono com qualquer
taxa de amostragem, com pelo menos 4,6 s e com a trama inteira lá dentro. Mostra
o indicativo, o número de passagem, o início da trama e o desvio da subportadora
em relação a 1500 Hz. Procura ±600 Hz (`--search` altera isso) e lê tramas a
partir de cerca de 25 dB-Hz de C/N0.

`selftest` verifica os valores de 16.7 e lê uma trama com ruído.

## 17. Anexo: o ALT-Modem

O ALT-Modem (Adaptive LDPC Transfer, secção 7.9) está documentado abertamente. Com
os dados deste capítulo pode construir o seu próprio emissor e recetor que funcione
com o StyXmtr. Os valores vêm do código-fonte (`src/dsp/datalink*.cpp`, para o
formato de imagem `src/app/strip_picture.cpp`, para a resposta automática
`src/app/file_modem.cpp`). Um teste volta a calcular os valores de verificação de
17.9 em cada compilação.

O procedimento é livre. Qualquer pessoa o pode reproduzir sem pedir autorização,
também nos seus próprios programas. Nada vai cifrado, e cada bloco leva o indicativo
de quem emite. O código-fonte do StyXmtr está público em github.com/DL1EGL/StyXmtr.
Encontra lá também um pequeno programa de referência em Python,
`tools/alt_modem_reference.py` (secção 17.10).

### 17.1 Visão geral

| Grandeza | Valor |
|---|---|
| Modulação | uma portadora, BPSK, QPSK, 8PSK ou 16APSK |
| Taxa de símbolos | 2100 símbolos/s |
| Forma de impulso | raiz de cosseno elevado, roll-off 0,2, ±12 símbolos |
| Centro no sinal de áudio | 1550 Hz |
| Largura de banda ocupada | 2520 Hz, de 290 a 2810 Hz acima da frequência de emissão (USB) |
| Proteção contra erros | LDPC com taxa 1/2, 2/3 ou 3/4, palavra de código de 16200 ou 3240 bits |
| Transmissão | uma série de blocos sem pausa, de 0,50 a 8,65 s por bloco |

O StyXmtr emite o sinal de áudio em USB-D, ou seja, sem equalizador nem compressor. Em
LSB-D fica em espelho, e então a outra estação também tem de pôr LSB. Um recetor não
precisa de saber nada sobre a amplitude, o nível escolhido ou a fase da portadora:
está tudo no sinal.

É assim que nasce uma transmissão: o nome do ficheiro e o ficheiro formam uma série de
bytes, a **transferência** (17.2). O emissor corta-a em pedaços e mete cada um num
bloco (17.3). Os bits do bloco são baralhados com números aleatórios, recebem proteção
contra erros e são reordenados (17.4, 17.5). Daí saem os símbolos, a que se juntam
símbolos conhecidos para o recetor (17.6), e no fim está o sinal de áudio (17.7).

Em todo este capítulo, os números de vários bytes começam pelo byte mais alto, e os
bytes pelo bit mais significativo. CRC-32 é a soma de verificação que o ZIP e o PNG
também usam (polinómio 0x04C11DB7, refletido, valor inicial e XOR final 0xFFFFFFFF).

Em vários sítios são precisos números aleatórios fixos. Vêm de um pequeno gerador
(xorshift32) que começa com uma semente (seed) diferente para cada fim:

```
next():                                  # 32-bit unsigned, state = seed at first
    state ^= state << 13
    state ^= state >> 17
    state ^= state << 5
    return state
```

### 17.2 A transferência

| Bytes | Conteúdo |
|---|---|
| 1 | comprimento L do nome do ficheiro, de 0 a 80 |
| L | nome do ficheiro em ASCII imprimível (0x20 a 0x7E). O StyXmtr substitui os outros caracteres por «_» e encurta os nomes demasiado longos antes da extensão |
| resto | o ficheiro, sem alterações |

A transferência tem um **identificador**: o CRC-32 de todos os seus bytes. O mesmo
ficheiro com o mesmo nome tem, portanto, sempre o mesmo identificador. Todas as
posições neste capítulo contam a partir do byte de comprimento, que tem a posição 0.

O StyXmtr aceita ficheiros até 4 MiB (4194304 bytes) e rejeita os vazios. Guarda
imagens (JPEG, JPEG 2000, PNG, GIF, BMP, AVIF e o formato de 17.11) e as extensões
`.txt`, `.adi`, `.csv`, `.gpx` e `.pdf`. Tudo o resto rejeita. As imagens próprias costuma
reduzi-las e emiti-las no formato de 17.11. Um ficheiro JPEG ou JPEG 2000 que já seja mais
pequeno sai sem alterações.

Uma **mensagem** é um ficheiro normal com a extensão `.txt`. O StyXmtr emite no
máximo 200 caracteres e mostra como mensagens os ficheiros de texto até 1000 bytes.
O texto vem em UTF-8 ou Windows-1252: o que não é UTF-8 válido, o StyXmtr lê como
Windows-1252. O nome é livre. O StyXmtr usa a data e a hora em UTC e um hífen, por
exemplo `261227143000-.txt`.

### 17.3 O bloco

Cada bloco vale por si. Diz a que transferência pertence e em que lugar ficam os seus
bytes. Por isso os blocos podem chegar por qualquer ordem, chegar duas vezes ou ser
repetidos mais tarde noutro nível.

A carga útil de um bloco:

| Bytes | Conteúdo |
|---|---|
| 1 | formato: 0x10 para um pedaço, 0x11 para um bloco de reserva (ver abaixo). Rejeitar outros valores |
| 4 | identificador da transferência |
| 3 | comprimento de toda a transferência em bytes |
| 3 | posição deste pedaço |
| 2 | comprimento deste pedaço, pelo menos 1 |
| 9 | indicativo, 12 caracteres de 6 bits cada |
| … | o pedaço, seguido de bytes zero até ao tamanho fixo |
| 4 | CRC-32 de tudo o que está antes, incluindo os bytes zero |

No indicativo, 0 significa «nenhum caráter», termina-o e preenche o resto. De 1 a 26
são A a Z, de 27 a 36 os algarismos 0 a 9, e 37 é «/». De 38 a 63 não aparecem, o
StyXmtr ignora-os. «DL1EGL» dá 4, 12, 28, 5, 7, 12 e seis vezes 0.

Quanto cabe depende do nível e do comprimento do bloco. n são os bits da palavra de
código, k os bits de dados que ela contém. **Pedaço** é o comprimento máximo do
pedaço, ou seja, a carga útil menos 26:

| Número de modo | Modo | n | k | Carga útil, bytes | Pedaço, bytes | Símbolos | Duração |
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

A carga útil passa a bits e preenche os primeiros dos k bits de dados. Os bits que
sobram no fim, porque k não é múltiplo de 8, são 0.

Que blocos escolhe é consigo. O StyXmtr emite blocos longos no nível escolhido. O
resto sai em blocos curtos, um modo mais acima na tabela (depois de QPSK 3/4,
portanto, QPSK 1/2; BPSK 1/2 fica igual), desde que juntos tenham menos símbolos do
que um bloco longo.

Os **blocos de reserva** são opcionais. Cada um substitui qualquer bloco perdido. Imagine
uma soma de controlo com a qual se pode recalcular um pedaço em falta: com dois blocos de
reserva são dois pedaços, sejam quais forem. Um emissor pode omiti-los e um recetor simples
pode ignorá-los. São construídos como acima, com estas diferenças: o formato é 0x11. Em vez
da posição está o número r do bloco de reserva, a partir de 0. O comprimento é S, e em vez
do pedaço seguem-se S bytes calculados a partir de toda a transferência (código de Cauchy):

```
K = ceil(total / S),   piece i = bytes i*S .. i*S + S-1 of the transfer, then zeros
spare block r = 0, 1, ...:
    byte j = sum over i = 0 .. K-1 of  (piece i)[j] * inverse((255 - r) XOR i)
GF(256), polynomial 0x11D:  a + b = a XOR b,   2 * a = a << 1, XOR 0x11D if above 255
K + number of spare blocks <= 256
```

S é livre, desde que caiba no bloco. O StyXmtr usa o maior pedaço do nível segundo a tabela
e acrescenta os blocos de reserva no fim, como blocos longos do mesmo nível. Com 10 ou 20 %
emite essa parte de K, arredondada. A partir de K = 256, e quando reenvia partes, não emite
nenhum.

### 17.4 Baralhar e proteger contra erros

Primeiro **baralham-se** os k bits de dados: a cada bit aplica-se um XOR com o bit
mais alto do número aleatório seguinte, semente 5, recomeçando em cada bloco. Os bits
zero que sobram no fim também são baralhados.

Depois vem o **código LDPC**. Acrescenta m = n − k bits de paridade aos k bits de
dados. Os bits de dados estão divididos em grupos de Z bits. Para cada grupo, a tabela
em 17.5 dá uma série de números t:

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

Para o recetor isto significa: a verificação i abrange todos os bits de dados que
atuam em sum[i], mais parity[i] e, exceto para i = 0, parity[i−1]. Juntos dão sempre
0.

Por fim os n bits são **reordenados**, para que uma perturbação breve atinja só um
pouco muitos lugares da palavra de código:

```
place = [0, 1, ..., n-1],   seed 4
for i = n-1 down to 1:
    j = next() mod (i + 1)
    swap place[i], place[j]
sent[place[i]] = codeword[i]                          # i = 0 .. n-1
```

### 17.5 As tabelas dos seis códigos

Cada grupo é uma série de números. Os primeiros grupos têm cada um a sua linha, depois
seguem-se grupos de três números, separados por «|». Entre parênteses está quantos
grupos têm que comprimento. Os grupos contam-se da esquerda para a direita e de cima
para baixo.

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

### 17.6 Os símbolos de um bloco

| Símbolos | Parte |
|---|---|
| 96 | preâmbulo: símbolos QPSK conhecidos, semente 4024 |
| 64 | número de modo, BPSK |
| depois 90 e 10 alternados | 90 símbolos de dados, 10 pilotos, até todos os n bits estarem emitidos |

Cada bloco termina com 10 pilotos. O seguinte vem logo a seguir, sem pausa.

**Atribuição dos bits.** Cada símbolo leva 1, 2, 3 ou 4 bits de `sent`, sendo o
primeiro o mais significativo. Os ângulos estão em graus e o módulo é 1, exceto em
16APSK:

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

**O preâmbulo e os pilotos** são símbolos QPSK. O seu valor de 0 a 3 são os dois bits
mais altos do número aleatório seguinte. Os pilotos têm a semente 3 e continuam ao
longo de todo o bloco: os primeiros 10 valores para o primeiro grupo, os 10 seguintes
para o segundo. Cada bloco recomeça do princípio.

**O número de modo** m está na tabela em 17.3. É emitido como uma de doze sequências
de Walsh. São sequências de 64 sinais que, duas a duas, diferem exatamente em metade
dos lugares, e por isso se distinguem mesmo com sinal fraco:

```
for i = 0 .. 63:                                      # seed 2, m = mode number
    r      = next() >> 31
    w      = (number of ones in (m AND i)) mod 2
    out[i] = -1 if r != w else +1
```

### 17.7 A forma do sinal

Os símbolos de todos os blocos formam uma só série de N símbolos. Cada um recebe a
forma de um impulso de raiz de cosseno elevado, e o conjunto é deslocado para 1550 Hz:

```
T = 1 / 2100 s,   b = 0.2
h(0)            = 1 - b + 4b/pi
h(+-1/(4b))     = b/sqrt(2) * ((1 + 2/pi) sin(pi/(4b)) + (1 - 2/pi) cos(pi/(4b)))
h(u) otherwise  = (sin(pi u (1-b)) + 4 b u cos(pi u (1+b))) / (pi u (1 - (4 b u)^2))
h(u)            = 0  for u < -12 and for u >= 12      (u in symbols)

x(t) = sum over i = 0 .. N-1 of  symbol[i] * h(t/T - 12 - i)
a(t) = Re( x(t) * exp(j 2 pi * 1550 Hz * t) ) / max |x|       (t = 0 at sample 0)
```

A série dura (N + 24) / 2100 segundos, arredondados para baixo a amostras inteiras.
Antes, o StyXmtr emite 0,4 s de silêncio, para o emissor estar ligado de certeza, e
depois 0,2 s. A taxa de amostragem é livre; o StyXmtr usa 16000 Hz. «max |x|» é o pico
mais alto da envolvente, medido nestas amostras. O StyXmtr modula até 0,891 desse
valor (−1 dBFS). Não corte os picos do sinal: isso custa margem, sobretudo em 16APSK.

### 17.8 Receber

A forma como um recetor trabalha é livre. É assim que o StyXmtr faz, e é fácil de
reproduzir:

1. Misturar o áudio de 1550 Hz para 0 Hz e filtrá-lo com o mesmo impulso de raiz de
   cosseno elevado. Quatro amostras por símbolo chegam.
2. Procurar o preâmbulo: comparar em cada lugar com os 96 símbolos conhecidos. Para
   que um desvio de frequência não atrapalhe, o StyXmtr soma os símbolos de 8 em 8 e
   experimenta depois desvios até ±64 Hz em passos de 8 Hz. O que conta é a parte da
   energia que corresponde ao preâmbulo. Para que também um desvio maior não atrapalhe,
   procura em cinco bandas lado a lado, deslocadas 0, ±128 e ±256 Hz. Cada uma precisa de
   um filtro próprio, pois com um desvio demasiado grande o filtro corta o sinal.
3. Ler o número de modo: experimentar as doze sequências. Com o preâmbulo dão também o
   desvio com uma precisão de 1 Hz. Agora conhece-se o comprimento do bloco.
4. Quando o bloco chegou inteiro, determinar com o preâmbulo, o número de modo e os
   pilotos o relógio, a frequência exata e a sua deriva. O relógio conta: se as placas
   de som diferem 50 ppm, no fim do bloco mais longo são já 0,9 símbolos. O StyXmtr
   compensa até 60 ppm.
5. Estimar continuamente a fase da portadora com os símbolos conhecidos e compensá-la.
6. Calcular para cada símbolo de dados uma probabilidade por bit, repor a ordem e
   descodificar o código LDPC de forma iterativa (belief propagation).
7. Se não resultar, os bits provisórios ajudam: com eles estima-se melhor a fase e
   descodifica-se mais uma vez. O StyXmtr faz isto até quatro vezes.
8. Desfazer o baralhamento, verificar CRC-32 e formato, e escrever o pedaço na sua
   posição.
9. Se houver pelo menos tantos blocos de reserva com o mesmo S como pedaços (de S bytes
   cada) a que falta alguma coisa, estes podem calcular-se: retirar de cada bloco de
   reserva os pedaços conhecidos e resolver depois o sistema de equações lineares em
   GF(256). Tem sempre exatamente uma solução.

Quando estão lá todos os bytes de uma transferência, o seu CRC-32 tem de dar o
identificador. Caso contrário, rejeite-a. Várias transferências podem alternar; o
StyXmtr guarda as últimas oito. Não confie em nenhum número do bloco antes de o
verificar: o comprimento do pedaço tem de caber no bloco, a posição mais o comprimento
na transferência (num bloco de reserva: K + r no máximo 255), e esta não pode passar de 4 MiB mais o nome. Também o nome do
ficheiro pode ser perigoso, por exemplo se trouxer um caminho.

Para o StyXmtr, as duas estações juntas podem estar no máximo a cerca de 320 Hz da
frequência, e esta pode andar até 1,5 Hz por segundo. A tabela seguinte dá a S/N
necessária em 3 kHz de largura de banda. Com ela chegaram na simulação 1500 de 1500
blocos, com ruído branco, até ±30 Hz de desvio, ±0,5 Hz/s de deriva e ±20 ppm de erro
de relógio:

| BPSK 1/2 | QPSK 1/2 | QPSK 3/4 | 8PSK 2/3 | 16APSK 2/3 | 16APSK 3/4 |
|---|---|---|---|---|---|
| −2,8 dB | 0,3 dB | 3,4 dB | 6,0 dB | 8,3 dB | 10,0 dB |

**Pedir o que falta.** Um pedido é uma transferência normal com o nome de ficheiro
`req.alt`. O indicativo no bloco diz quem pede. O ficheiro contém:

| Bytes | Conteúdo |
|---|---|
| 1 | formato, sempre 0x01 |
| 4 | identificador da transferência em causa |
| 3 | o seu comprimento em bytes |
| 3 + 3 por cada uma | posição e comprimento de cada parte em falta |

São 1 a 100 partes, por ordem crescente e com espaço entre elas. Se houver mais
falhas, a última parte vai até ao fim da última falha. O StyXmtr emite os pedidos em
QPSK 1/2, ou em BPSK 1/2 se a imagem chegou assim. Para os blocos vale a regra de
17.3, por isso os pedidos curtos saem como bloco curto em BPSK 1/2. Quem emitiu o
ficheiro envia esses bytes em blocos novos com o mesmo identificador, em qualquer
nível. O StyXmtr usa um nível mais robusto do que antes.

**Pedir e reenviar automaticamente.** Ambas as coisas são opcionais. No StyXmtr é o
operador que as liga com **REQ Auto** e **REQ Ack Auto**. Se o seu programa também o
fizer, o melhor é respeitar os mesmos tempos, para que as estações não emitam umas
por cima das outras:

* **Pedir:** depois do fim da transmissão, esperar 4 s mais um tempo aleatório até 3
  s. Se entretanto começar uma transmissão, esperar de novo depois dela. Por
  transferência saem no máximo dois pedidos. Se o primeiro não trouxe nada de novo,
  o segundo segue, no mínimo, 15 s depois do fim do primeiro, mais a mesma espera que
  antes dele. Os 15 s voltam a contar depois de cada sinal de outra estação.
  Se faltarem partes de várias transferências, o StyXmtr pede-as à vez, cada uma com um
  pedido próprio e com as mesmas esperas entre eles.
* **Reenviar:** esperar até que durante 9 s não se tenha ouvido nenhum sinal do
  ALT-Modem. É mais do que a espera antes de um pedido. Assim, todas as estações
  podem pedir, e um só reenvio com todas as partes pedidas serve para todas. O
  StyXmtr reenvia automaticamente no máximo três vezes por transferência.
* **Só a estação visada:** o StyXmtr guarda as suas últimas oito transferências. Se
  não conhecer o identificador ou se uma parte ficar fora do ficheiro, fica calado.
  Se faltar algo num pedido, ninguém o volta a pedir.
* **A mesma frequência:** o StyXmtr só responde se a frequência ajustada estiver no
  máximo a 100 Hz daquela em que decorreu a transferência.

Através de um satélite ouvimo-nos a nós próprios. Por isso, o StyXmtr ignora tudo o
que chega durante a sua própria transmissão e até 1 s depois. Só no autoteste trata
a sua própria transmissão como a de outra estação. Também para o seu programa é uma
boa forma de verificar o pedido e o reenvio sem uma segunda estação.

### 17.9 Valores de verificação

Com estes valores pode verificar o seu próprio emissor passo a passo:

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

As amostras valem para a série sozinha, sem o silêncio antes e depois, calculadas com
max |x| = 1 (17.7). Verificam de uma vez a forma do impulso, a posição no tempo e a
portadora.

### 17.10 O programa de referência

`tools/alt_modem_reference.py` é um pequeno codificador e descodificador em Python que
só precisa de numpy. Foi escrito apenas a partir deste capítulo, sem nenhuma parte do
StyXmtr. Verificámo-lo com o StyXmtr nos dois sentidos.

```
python alt_modem_reference.py encode foto.jp2 DL1EGL 1 alt.wav --rate 48000
python alt_modem_reference.py encode foto.jp2 DL1EGL 1 alt.wav --reserve 10
python alt_modem_reference.py decode gravacao.wav --out pasta
python alt_modem_reference.py request gravacao.wav DL2XYZ request.wav
python alt_modem_reference.py encode foto.jp2 DL1EGL 0 again.wav --parts 1404..4211,20500..20999
python alt_modem_reference.py pack foto.jpg foto.sxp --quality 50
python alt_modem_reference.py unpack foto.sxp foto.png
python alt_modem_reference.py selftest
```

`encode` escreve uma transmissão num ficheiro WAV: ficheiro, indicativo, nível de 0
(BPSK 1/2) a 5 (16APSK 3/4). Injetada num emissor SSB em USB, é uma transmissão do
ALT-Modem na frequência ajustada. Sem `--rate` são 48000 amostras por segundo.
`--reserve` acrescenta blocos de reserva, em percentagem dos blocos longos.

`decode` lê o áudio de um recetor SSB em USB a partir de um ficheiro WAV mono. Mostra
cada bloco com nível, indicativo e posição, e com `--out` guarda os ficheiros
completos. Foi pensado para gravações, não para receção em direto. Lemos com ambos
quatro gravações feitas pelo QO-100: em QPSK e 8PSK saíram os mesmos ficheiros; em
16APSK no limite, o StyXmtr leu mais um bloco em duas delas.

`request` procura numa gravação a última transferência incompleta e escreve o pedido
correspondente, com o indicativo da estação que pede. `encode` com `--parts` é a
resposta: emite de novo apenas esses bytes da transferência. As posições estão na
saída de `decode`. O ficheiro e o nome têm de ser os mesmos da primeira vez, senão o
identificador muda. O programa não responde sozinho.

`selftest` verifica os valores de 17.9 e lê uma transmissão com ruído em cada nível e
outra a que faltam dois blocos.

`pack` e `unpack` convertem imagens para o formato de 17.11 e de volta. `unpack` aceita
também um ficheiro que acaba a meio e mostra o que se vê até aí. Só estes dois precisam
ainda do Pillow 11.3 ou posterior, porque contém um codec AV1.

### 17.11 O formato de imagem

Para o ALT-Modem uma imagem é um ficheiro como qualquer outro, por isso também pode emitir
JPEG ou PNG. Para as imagens próprias, o StyXmtr usa um formato que já mostra algo durante
a transferência: uma pequena **pré-visualização** da imagem inteira e depois a imagem
nítida em **faixas** horizontais. Cada parte lê-se por si só. Uma falha custa, por isso,
apenas a faixa em que está.

O nome do ficheiro termina em `.sxp`, mas o formato reconhece-se pelos primeiros quatro
bytes:

| Bytes | Conteúdo |
|---|---|
| 4 | Marca «SXP1» (53 58 50 31) |
| 2 | Largura W em píxeis |
| 2 | Altura H em píxeis |
| 2 | Altura S de uma faixa, par e no mínimo 16 |
| 3 | Comprimento da pré-visualização em bytes |
| 3 cada | Comprimento de cada faixa em bytes, de cima para baixo |
| … | a pré-visualização |
| … | as faixas, de cima para baixo |

Há H / S faixas, arredondando para cima. Todas têm W píxeis de largura e S de altura; a
última tem a altura que restar. A pré-visualização tem um quarto da largura e da altura,
também arredondando para cima. Uma imagem pode ter no máximo 8192 píxeis por lado e 16
milhões de píxeis ao todo.

A pré-visualização e as faixas são, cada uma, uma única imagem fixa em **AV1**, como as
dos ficheiros AVIF:

* 8 bits por cor, resolução de cor 4:2:0. Cada valor de cor fica no centro dos seus quatro
  píxeis.
* Cores sRGB, convertidas com a matriz de BT.601, gama completa de 0 a 255. Isto vale
  sempre, diga o cabeçalho AV1 o que disser.
* Cada OBU, ou seja, cada secção do fluxo de dados AV1, indica o seu comprimento. O
  StyXmtr omite o Temporal Delimiter do início (12 00), porque aqui não diz nada.

Quanto comprime é consigo. O recetor não precisa de nenhum dos valores seguintes. Só
ajudam se as suas imagens deverem ficar mais ou menos do tamanho das do StyXmtr:

* Faixas de 64 píxeis de altura. Com 128 píxeis poupa-se cerca de 4 % dos dados, mas
  a imagem fica nítida em passos mais grosseiros. Com 32 píxeis são precisos 16 a 19
  % a mais.
* Codificador libaom com `tune=iq`, `cpu-used` 6 e quantizador fixo de 0 a 63: 60
  para *Low*, 52 para *Normal*, 44 para *High* e 46 para a pré-visualização.
* No máximo 0,3, 0,6 ou 1 bit por píxel para todo o ficheiro. Se for maior, o
  StyXmtr sobe o quantizador das faixas em passos de 3 até caber ou chegar a 63.

É assim que um recetor mostra a imagem: logo que o cabeçalho e os comprimentos estejam lá,
sabe onde está cada parte. Quando a pré-visualização está completa, amplia-a para a imagem
inteira. Cada faixa completa fica por cima, no seu lugar. Também aqui, verifique cada
número antes de reservar memória, e rejeite as partes cujo tamanho não corresponda ao
cabeçalho.

Para verificar, uma imagem de 32 × 32 píxeis em duas faixas, com 140 bytes:

```
5358503100200020001000002D0000260000260A081808BF6880868342322117878786218492
493E454000903EB0D3FD8AFADE26CCE04E70A5B3EB6594A61A120A091810FFED1010D0684032
1917878786218492493E400000AEBC3B178082A6FBBDED131ED00A091810FFED1010D0684032
1917878786218492493E400000AEBC3B177CB5818CC9051594D0
```

A pré-visualização começa no byte 19, as faixas em 64 e 102. A metade superior tem a cor
RGB 200, 40, 40, a inferior 30, 60, 190. O seu resultado pode diferir em 1, conforme o
arredondamento.
