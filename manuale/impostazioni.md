# Impostazioni, monitor e log

## Impostazioni dell'applicazione

Si aprono con **⚙ › Impostazioni dell'applicazione…** (++ctrl+comma++) in alto a destra. Il menu ⚙ ha solo comandi: Manuale, Impostazioni dell'applicazione, Impostazioni dello strumento, Collegamento MIDI, Controlla gli aggiornamenti, Segnala un problema, Log, il progetto su GitHub e Informazioni.

![Impostazioni](img/impostazioni.png){ .schermata }

| Gruppo | Impostazione | Effetto |
| --- | --- | --- |
| **Interfaccia** | **Lingua** | Del sistema, italiano o inglese. Cambia subito. |
| | **Finestra**: **Massimizzata all'avvio**, **Mostra il logo all'avvio** | Come si apre l'app. |
| | **Dimensione**: **Automatica**, da 100% a 250% | Quanto sono grandi scritte e comandi. **Automatica** sceglie in base allo schermo: su un monitor 4K con il ridimensionamento di Windows al 100% diventa 150%; dove il sistema ingrandisce già (per esempio Windows al 150%, o macOS) resta 100%. Una dimensione diversa vale dal prossimo avvio: **Riavvia ora** chiude l'app (chiedendo prima delle modifiche non salvate) e la riapre. |
| | **Icone**: **Mostra le icone** | Le icone del set S90 ES accanto al nome delle schede, degli editor e dei comandi principali (Leggi, Invia, Store, Ricevi, Trasmetti…) e nell'indicatore del collegamento. Attiva di serie. In modalità touch le icone delle schede stanno sopra il nome, più grandi. |
| | **Clic sul data dial**: **Tutti i suoni del banco** o **Tendina** | Che cosa apre il clic sul data dial del pannello. L'altra vista resta disponibile con il tasto destro o una pressione lunga sul dial. |
| | **Lente**: **Attiva** e ingrandimento | Un cerchio che segue il mouse e ingrandisce pulsanti e scritte del pannello. |
| | **Tema**: **Come il sistema**, **Scuro**, **Chiaro**, **Alto contrasto** | I colori dell'app. *Come il sistema* segue il chiaro o lo scuro del computer; *Alto contrasto* ha testi bianchi su nero e bordi netti. Il pannello dello strumento resta com'è. |
| | **Tocco**: **Comandi grandi per le dita (tablet)** | Pulsanti e campi più grandi. |
| **Editor** | **Mostra l'indirizzo SysEx dei parametri (debug)** | Per chi lavora con la Data List: nella striscia in basso compare l'indirizzo di ogni parametro. |
| **Catalogo Suoni** | **Chi lo usa**: **Solo io**, **Tutti gli utenti**, **Altra cartella…** | Dove sta l'archivio del catalogo (vedi sotto). |
| **Log su file** | **Conserva i log per** | Da 7 giorni a sempre. |
| | **Traffico MIDI**: **Scrivi nel log ogni messaggio MIDI** | Utile per segnalare un problema di comunicazione. |
| | **Mostra il log…**, **Copia il log di oggi**, **Salva il log di oggi…** | Per leggerlo, o allegarlo a una segnalazione. |
| **Aggiornamenti** | **Versioni nuove**: **Chiedi**, **Automatico**, **Non controllare** | Che cosa fa l'app quando esce una versione nuova (vedi [Aggiornamenti](#aggiornamenti)). |
| | **Canale**: **Versioni finali**, **Anche le beta** | Quali versioni proporre. Chi usa una beta parte da «Anche le beta». |
| | **Controlla ora** | Cerca subito una versione nuova. |

Le impostazioni del collegamento (porte, Device Number, canale) sono nella finestra [Collegamento MIDI](collegamento.md#la-finestra-collegamento-midi).

### Spostare il catalogo

Il catalogo copia le librerie importate nella sua cartella, con preferiti, valutazioni e commenti; i file originali non si toccano.

- **Solo io**: nei tuoi Documenti; lo vede solo il tuo utente (predefinito).
- **Tutti gli utenti**: nella cartella condivisa del computer; tutti gli utenti lavorano sullo stesso catalogo. Un amministratore deve creare la cartella una volta e dare il permesso di scrittura.
- **Altra cartella…**: una cartella scelta da te.

Scegliendo una cartella nuova l'app chiede che cosa fare:

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Scegli la cartella]) --> B{Che cosa contiene?}
        B -- vuota --> C{"Sposta qui il catalogo<br/>o Inizia un catalogo vuoto?"}
        B -- "un altro catalogo" --> D[Usa questo catalogo]
    end
    subgraph AP[App]
        E["Copia il catalogo; toglie il vecchio<br/>solo se la copia è completa"]
        F[Parte da un catalogo vuoto]
        G["Usa quello trovato; il precedente<br/>resta dov'era"]
    end
    C -- sposta --> E
    C -- vuoto --> F
    D --> G
```

## Monitor MIDI

Fai clic su **MIDI ▸** in basso a sinistra. Il monitor mostra i messaggi inviati e ricevuti, con i SysEx Yamaha spiegati in chiaro (per esempio *Bulk Dump 40 00 20 · 42 byte*, *Parameter Change*).

![Il monitor MIDI](img/monitor.png){ .schermata }

| Comando | Effetto |
| --- | --- |
| **Inviati**, **Ricevuti**, **Porte ausiliarie** | Quali direzioni vedere. |
| **SysEx**, **Note, controller, programmi** | Quali tipi di messaggio vedere. |
| **Pausa** / **Riprendi** | Ferma l'elenco per leggerlo. |
| **Segui l'ultimo** | L'elenco scorre con i nuovi messaggi. |
| **Copia**, **Salva…**, **Svuota** | Clic su una riga per sceglierla (++ctrl++ + clic o ++shift++ + clic per più righe), poi Copia. |

Active Sensing e MIDI Clock non sono mostrati.

È lo strumento giusto per capire che cosa succede: se lo strumento risponde, se un messaggio parte davvero, quanto ci mette una risposta.

## Log

L'app scrive un **file di log al giorno** nella sua cartella dei dati (sottocartella `logs`); quelli più vecchi del periodo scelto si cancellano all'avvio. Il log registra le operazioni, gli errori e, se l'hai acceso, il traffico MIDI (i SysEx lunghi accorciati ai primi byte).

**⚙ › Log…** (o **Impostazioni › Mostra il log…**) apre il visualizzatore. Si apre su **Avvisi ed errori**: quelli di tutti i giorni conservati, dal più recente, senza doverli cercare; il menu ⚙ dice quanti ce ne sono oggi. **Tutto il giorno** mostra un giorno intero, con la ricerca e, a richiesta, il traffico MIDI. Le righe si scelgono (++ctrl++ o ++shift++ + clic per più righe) e si copiano.

Per segnalare un problema: **Impostazioni › Copia il log di oggi** (e incollalo nella segnalazione) o **Salva il log di oggi…**, meglio con **Scrivi nel log ogni messaggio MIDI** acceso mentre ripeti l'operazione. Vedi anche [Segnalare un problema](problemi.md#segnalare-un-problema).

## Prove con lo strumento (modalità sviluppatore)

In **⚙ › Impostazioni dell'applicazione › Sviluppatore** si accende la **modalità sviluppatore**: nel menu ⚙ compare **Prove con lo strumento…**. Servono a misurare come risponde lo strumento e a mandare i risultati allo sviluppatore.

**Avvia le prove** fa tutto da sola, in circa due minuti; intanto non toccare lo strumento:

- **R1 – Risposte per modo**: in VOICE (con una voce e con un kit), PERFORM, MULTI e MASTER, quali edit buffer rispondono alla richiesta dell'app;
- **R2 – Tempi di risposta**: quanto tarda la risposta a strumento fermo e subito dopo un cambio di programma.

Le prove non scrivono nulla nella memoria dello strumento: cambiano modo e programma e alla fine rimettono ciò che era scelto, compreso l'edit buffer con eventuali modifiche non memorizzate. Mentre girano l'app non fa le sue letture automatiche. **Interrompi** salta alle operazioni finali che rimettono lo stato iniziale.

Alla fine la finestra mostra gli esiti e **che cosa ne segue** per l'app; il rapporto completo (con le tabelle dei tempi) è un file nella cartella dei log: **Apri il rapporto**, oppure **Copia il rapporto** per incollarlo in un messaggio.

## Aggiornamenti

Una volta al giorno, poco dopo l'avvio, l'app guarda su GitHub se è uscita una versione nuova. Legge solo l'elenco delle versioni: non invia nulla su di te, sul computer o su come usi l'app. Senza rete non dice nulla e riprova il giorno dopo. Per cercare subito: **⚙ › Cerca aggiornamenti…**, oppure **Controlla ora** nelle Impostazioni o nelle **Informazioni**.

Quando c'è una versione nuova si apre una finestra con le sue novità:

| Comando | Che cosa fa |
| --- | --- |
| **Aggiorna ora** | Scarica la versione nuova, ne controlla l'impronta (SHA-256) e la installa. Su Windows l'installazione parte quando l'app si chiude (prima chiede delle librerie non salvate) e poi l'app si riapre; su Linux l'AppImage nuova prende il posto di quella in uso, che resta accanto come copia `.bak`. |
| **Scarica** | Dove l'app non sa installare da sé (macOS, versione portabile di Windows, Linux senza AppImage): apre lo scaricamento nel browser. |
| **Più tardi** | Te lo richiede al prossimo controllo. |
| **Salta questa versione** | Non la propone più; le versioni successive sì. |
| **Da ora aggiorna in automatico** | Le prossime versioni si scaricano da sole e si installano quando chiudi l'app. Si cambia nelle Impostazioni. |

**Tornare indietro**: se dopo un aggiornamento la versione nuova non arriva ad aprirsi per due volte di fila, al successivo avvio una finestra propone di **tornare alla versione precedente**. Anche nelle Impostazioni, sotto Aggiornamenti, **Torna alla …** fa lo stesso quando vuoi. Su Linux si rimette la copia `.bak` dell'AppImage; altrimenti l'app scarica e installa la versione precedente, controllata come un aggiornamento. Quella lasciata non viene riproposta finché non esce una versione più nuova.

**Aggiorna ora** è spento mentre è in corso un trasferimento con lo strumento o suona il MIDI Player. Un file scaricato che non corrisponde all'impronta della versione viene cancellato. Librerie, catalogo, copia dello strumento, scaletta e impostazioni non si toccano. Al primo avvio della versione nuova l'app ne mostra le novità.

## Informazioni

Il menu ⚙ apre anche **Informazioni su S90ES Architect**: versione, crediti, licenze dei caratteri e le **note di rilascio**, con le novità di ogni versione.

![Informazioni](img/informazioni.png){ .schermata }

## Impostazioni dello strumento (UTILITY)

Le impostazioni generali dell'S90 ES, quelle che sullo strumento stanno sotto [UTILITY]. Si aprono con il tasto [UTILITY] del pannello, con **⚙ › Impostazioni dello strumento (UTILITY)…** o con ++ctrl+u++. All'apertura l'app le legge dallo strumento; ogni modifica parte subito.

La finestra occupa quasi tutto lo schermo e mostra **tutte le sezioni insieme**, in colonne: su uno schermo 1080p si vede tutto senza scorrere. Una sezione lunga continua nella colonna successiva («segue»). I pulsanti in alto (**Tutte**, **Generali**, **MIDI**, **Controller**, **Master EQ ed effetto**) mostrano una sezione sola. Il valore sta accanto al suo comando. Passando con il mouse sul nome di un'impostazione si legge che cosa fa.

**↶ Annulla** e **↷ Ripeti** (anche ++ctrl+z++ e ++ctrl+y++) riportano indietro o rifanno le modifiche fatte nella finestra, una alla volta, e le inviano subito allo strumento; le scelte segnate con ⚠ chiedono conferma anche qui.

![Impostazioni dello strumento](img/strumento.png){ .schermata }

| Sezione | Che cosa c'è |
| --- | --- |
| **Generali** | Volume, Master Tune, Note Shift, trasposizione e ottava, curva di velocity e velocity fissa, Local Control, guadagno dell'ingresso A/D e delle uscite, Power On Mode, AutoLoad, mLAN Monitor. |
| **MIDI** | Canale di ricezione e di trasmissione, MIDI IN/OUT (prese MIDI, USB o mLAN), Thru, MIDI Control Mode, ricezione e trasmissione di Bank Select e Program Change, GM/XG On per il Multi, Effect Bypass. |
| **Controller** | Numeri di controllo di Assign A/B e 1/2, BC, FC1/FC2, RB, Foot Switch, curva del BC, sustain, comandi dell'arpeggio e sua uscita MIDI. |
| **Master EQ ed effetto** | Le cinque bande del Master EQ e l'accensione del Master Effect (il tipo si sceglie sullo strumento). |

Le scelte segnate con ⚠ chiedono conferma, perché possono interrompere il collegamento o zittire la tastiera: Local Control, i canali, MIDI IN/OUT, il MIDI Control Mode, Bank Select e Program Change.

!!! note "Per conservare le modifiche"
    Le modifiche valgono fino allo spegnimento dello strumento. Per tenerle, premi [STORE] in modo UTILITY sullo strumento. Non ci sono le impostazioni delle schede Plug-in né le destinazioni degli slider del Master Effect.

