# Librarian

Il **Librarian** gestisce le librerie: una memoria USER completa dello strumento, cioè voci, drum kit, banchi PLG, performance, multi e master, con un commento per ogni posizione.

Il formato dell'app è **`.s90es`** («Libreria S90ES Architect»): ha lo stesso contenuto dei file `.all` di ES Tools, che restano compatibili in apertura e salvataggio. Una libreria si può anche aprire e salvare direttamente nei file dello strumento, da mettere su una penna USB:

| Formato | Che cosa tiene | Quando usarlo |
| --- | --- | --- |
| **`.s90es`** | Tutto, con i commenti, nessun limite sul nome | Il file di lavoro, predefinito |
| `.all` | Come `.s90es` | Per scambiare librerie con chi usa ES Tools |
| **`.S7A`** (All) | Tutto tranne i commenti; in più impostazioni, arpeggi utente e catena dello strumento | Sulla penna USB: lo strumento carica tutto con FILE › LOAD, tipo All |
| **`.S7V`** (All Voice) | Solo le voci: USER1, USER2, drum kit, PLG | Sulla penna USB: FILE › LOAD, tipo All Voice (o Voice per una sola) |
| `.S7E` | Come `.S7V`, nel formato del Voice Editor Yamaha | Per il Voice Editor Yamaha, o sulla penna USB |

Per lo strumento il nome del file sta in **8 caratteri** (lettere, cifre, `-` o `_`): l'app lo controlla quando salvi in `.S7A`, `.S7V` o `.S7E`.

![Il Librarian](img/librarian.png){ .schermata }

## La finestra

- **Linguette** in alto: una per ogni libreria aperta, con un **pallino arancione** se ha modifiche non salvate (anche accanto al nome della libreria) e **×** per chiuderla. **+** apre o crea un'altra libreria.
- **Il nome della libreria** in cima alla colonna di sinistra: un clic (o un tocco) lo **rinomina**. Una libreria già salvata rinomina anche il suo file.
- **A sinistra**: i comandi dei file e l'elenco dei **banchi**, con quante posizioni sono occupate (per esempio *Voice · 128/128*). I banchi PLG dicono *serve la scheda*.
- **Al centro**: le posizioni del banco scelto, con nome, categoria e commento.
- **A destra**: i dettagli della posizione scelta: il **commento** (si scrive lì), la **categoria** (per voci, drum kit, voci PLG e performance), le voci che **usa** e chi la **usa**.

| Comando | Che cosa fa |
| --- | --- |
| **Nuova…** | Chiede il nome e apre una libreria vuota in una nuova linguetta. |
| **Apri…** | Mostra le librerie della **cartella delle librerie** (*Documenti/S90ES Architect/Librerie*), le più recenti prima; **Sfoglia…** apre qualsiasi altro file: `.s90es`, `.all`, `.S7A`, `.S7V`, `.S7E`. Un file dello strumento aperto resta legato a sé: **Salva** lo riscrive nello stesso formato. Si aprono anche i file dell'**S90** e del **Motif**, Voice Editor (`.W4E`, `.W2E`), Voice (`.W4V`, `.W2V`) e All (`.W4A`, `.W2A`, solo voci, drum kit e voci PLG), e quelli del Voice Editor del **Motif Rack** (`.W6E`, 256 voci in USER1 e USER2): voci, drum kit e voci PLG vengono convertiti per l'S90 ES con lo stesso risultato del Voice Editor S90 ES di Yamaha, in una libreria nuova («… (da S90)», «… (da Motif)», «… (da Motif Rack)») da salvare dove vuoi. Gli Element e i tasti che usavano campioni (waveform utente) restano spenti, come nella conversione Yamaha. Si apre anche un file **SysEx** dell'S90 ES (`.syx`, e i file di un solo suono di ES Tools: `.voi`, `.drm`, `.prf`, `.mix`, `.mst`): diventa una libreria nuova («… (SysEx)») con voci, drum kit, voci PLG, performance, multi e master; i suoni presi dalla memoria vanno nella loro posizione, quelli dell'edit buffer nella prima posizione libera del loro tipo. Riaprire un file già aperto porta alla sua linguetta. |
| **Salva** | Una libreria nuova va nella cartella delle librerie con il suo nome, in `.s90es`. Se il formato del file non può tenere tutto (per esempio un `.S7V` con delle performance), l'app lo dice e apre **Salva con nome…**. |
| **Salva con nome…** | Nome, cartella e formato (vedi la tabella sopra). Il salvataggio è sicuro: file temporaneo, copia `.bak`, ripristino automatico se qualcosa va storto. |
| **Aggiungi voci da un file…** | Aggiunge a **questa** libreria le voci di un altro file (S90 ES, S90, Motif, Motif Rack, Motif ES, MO, Rack ES, SysEx), adattandole all'S90 ES, dalla posizione USER scelta in avanti. Per aprire un file come libreria a sé usa **Apri…**. |

![Apri una libreria](img/librarian-apri.png){ .schermata }

### Modifiche non salvate e recupero

- Chiudendo una linguetta con modifiche, l'app chiede se salvarla.
- Chiudendo l'app, chiede **per ogni libreria** con modifiche se salvarla; altrimenti le modifiche vanno perse.
- Ogni minuto l'app tiene una **copia di recupero** delle librerie modificate. Se l'app si chiude male (blocco, mancanza di corrente), alla partenza successiva propone di **riaprirle**: tornano con le modifiche ancora da salvare, legate al loro file. Le copie si cancellano quando l'app si chiude normalmente.

## Organizzare i suoni

| Per | Fai così |
| --- | --- |
| Rinominare | La **matita ✎** accanto al nome (compare sulla riga scelta o sotto il puntatore; in modalità tocco sempre), oppure ++f2++. |
| Cambiare categoria o commento | Nei dettagli a destra, per la posizione scelta; per più posizioni insieme **Proprietà…**: spunta che cosa cambiare (categoria, commento), il resto resta com'è. Un solo passo di annulla. |
| Aprire nell'editor | **Doppio clic** sulla riga, o **Apri nell'editor**. |
| Ascoltare | ++enter++ sulla riga scelta, o **Ascolta**: il suono va nell'edit buffer (niente in memoria) e l'app suona una breve frase adatta alla categoria; **Interrompi** la ferma. Se lo strumento è in un altro modo, prima viene scelto il primo programma del tipo giusto (per esempio PRE1 001 per una voce). |
| Ascoltare mentre sfogli | **Ascolta alla scelta**: ogni posizione che scegli (e su cui ti fermi un attimo) va nell'edit buffer dello strumento, senza frase di prova: suoni tu. Come il Monitor del Voice Editor Yamaha. |
| Cercare | Il campo in alto (++ctrl+f++): nome, categoria o commento, in **tutti i banchi di tutte le librerie aperte**. ++enter++ o doppio clic porta alla posizione. |
| Scegliere più posizioni | ++ctrl++ + clic, ++shift++ + clic, **Seleziona tutto** (++ctrl+a++), **Inverti**; **Deseleziona tutto** (++esc++) lascia solo la posizione corrente. |
| Spostare | **▲ ▼**, oppure **trascina** le righe scelte nella lista. Su un tablet: pressione prolungata, poi trascina. |
| Copiare in un'altra libreria | Trascina le righe sulla **linguetta** dell'altra libreria: vanno nel primo tratto libero dello stesso banco. |
| Copiare e incollare | **Copia**, scegli dove, **Incolla**: le posizioni incollate sostituiscono quelle scelte. |
| Svuotare | **Svuota**. |
| Scambiare due posizioni | **Scambia…**, anche tra banchi diversi dello stesso tipo. |
| Riordinare davvero | **Ordina la selezione ▾**: per nome (A → Z, Z → A), per categoria, per commento. |
| Solo guardare in un altro ordine | Clic sull'intestazione di una colonna: la vista si ordina, la memoria no. **Posizione** torna all'ordine dello strumento. |
| Annullare | **Annulla** / **Ripeti**: ogni operazione è un passo. |

### Le dipendenze

Una performance usa fino a 4 voci, un multi fino a 16, e un master richiama una voce, una performance o un multi. Il Librarian lo sa:

- le righe hanno le etichette **usa** e **usata**, oltre al colore;
- quando sposti o scambi una voce, le performance e i multi che la usano **puntano alla nuova posizione**;
- quando copi una performance o un multi, l'app può portare con sé le voci che usa. Nel menu **⋯** scegli se farlo **sempre**, **mai** o **chiedendo** ogni volta. Le voci già presenti altrove si riusano, le altre vanno nelle prime posizioni libere.

### Duplicati

**Duplicati…** trova le posizioni con lo stesso tipo e gli stessi dati. Il commento non conta; il nome conta, salvo l'opzione **Il nome non conta**. Le posizioni vuote dello strumento (con il nome «Init…», come «Init Voice» o «Init Multi») restano fuori. Per ogni gruppo spunti le copie da svuotare; la prima non spuntata resta, e le parti che usavano le altre puntano a lei. Si può annullare.

### Controllare prima di trasmettere

⋯ › **Controlla la libreria…** segnala le voci usate che mancano e le schede PLG necessarie. Gli stessi avvisi compaiono prima di trasmettere.

## Ascoltare e modificare

| Comando | Che cosa fa |
| --- | --- |
| **Ascolta** | Manda il suono scelto all'edit buffer dello strumento. Non si memorizza nulla. |
| **Seleziona sullo strumento** | Manda il Program Change: lo strumento richiama quello che ha **nella sua memoria** in quella posizione, non la versione della libreria. |
| **Apri nell'editor** | Apre il suono nel suo [editor](editor.md). Alla fine, **Rimetti nella libreria** lo riporta qui. |
| **Dall'edit buffer** | Sostituisce la posizione scelta con il suono che c'è ora nell'edit buffer dello strumento. |

## Ricevere dallo strumento

**Ricevi dallo strumento…** legge i banchi scelti dalla memoria dello strumento e sostituisce gli stessi banchi nella libreria (si può annullare). **Nello strumento non si scrive nulla.** Per alcune posizioni c'è **Ricevi la selezione**.

```mermaid
sequenceDiagram
    actor Tu
    participant App as Librarian
    participant S90 as S90 ES
    Tu->>App: Ricevi dallo strumento… (banchi scelti)
    loop per ogni posizione dei banchi scelti
        App->>S90: Dump Request (posizione)
        S90-->>App: Bulk Dump
        App->>App: mette il suono nella libreria
    end
    App-->>Tu: resoconto, la libreria è modificata
    Note over App: anche la copia dello strumento si aggiorna
```

!!! note "Voci PLG"
    Le voci delle schede PLG non rispondono alla richiesta di dati: non si ricevono.

## Trasmettere allo strumento

**Trasmetti allo strumento…** scrive i banchi scelti nella memoria dello strumento. Ogni posizione occupata sostituisce quella dello strumento, poi viene **riletta e controllata**; le posizioni vuote non si inviano. **Trasmetti la selezione…** scrive solo le posizioni scelte (con le voci che usano, se lo chiedi: partono prima).

Durante un trasferimento una barra in fondo alla finestra, su ogni pagina, mostra a che punto è, la percentuale e il tempo che manca; **Interrompi** lo ferma dopo la posizione in corso. Intanto puoi sfogliare il catalogo, riordinare le librerie e modificare negli editor: le modifiche per lo strumento aspettano e partono alla fine, nell'ordine. I brani del MIDI Player si suonano dopo.

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Inizio]) --> B["Trasmetti allo strumento…"]
        B --> C[Scegli i banchi]
        C --> D{"Scrivi nello strumento?"}
        D -- no --> Z([Fine])
    end
    subgraph AP[App]
        E[Avvisi: voci mancanti, schede PLG]
        F{Comunicazione instabile?}
        G[Scrive una posizione]
        H[La rilegge e confronta]
        I[Resoconto]
    end
    subgraph S["S90 ES"]
        M[(Memoria USER)]
    end
    C --> E --> D
    D -- sì --> F
    F -- "no" --> G
    F -- "sì: solo se forzi, per questa volta" --> G
    G --> M
    M -.-> H
    H --> G
    H --> I --> Z
```

!!! warning "Sovrascrittura"
    Quello che c'è in quelle posizioni dello strumento va perso. Se non l'hai salvato, prima ricevi i banchi in una libreria e salvala.

## Salvare per lo strumento (penna USB)

In **Salva con nome…** scegli il formato dello strumento:

- **`.S7V`** (o `.S7E`): le voci della libreria. Le posizioni vuote ricevono una voce iniziale (*Init Voice*, *Init Kit*).
- **`.S7A`**: tutta la libreria. Un file All contiene anche le impostazioni dello strumento, gli arpeggi utente e la catena, che una libreria non ha: l'app li prende **senza cambiarli** da un file All salvato dal tuo S90 ES (per esempio il backup fatto con FILE › SAVE, tipo All). Se la libreria è stata aperta da un `.S7A`, usa quello; altrimenti te lo chiede. Accanto al `.S7A` l'app crea un file `.S8A` vuoto con lo stesso nome, come fa lo strumento: copiali entrambi sulla penna.

!!! warning "Prima di caricare"
    Il caricamento sostituisce la memoria utente dello strumento (con All anche le impostazioni, a meno di spuntare *without System*). Prima salvala sulla penna con **FILE › SAVE**, tipo **All**. I file scritti dall'app si ricostruiscono identici agli originali Yamaha, ma il caricamento sullo strumento è ancora da provare.

## La copia dello strumento

L'app ricorda la memoria USER dello strumento così come l'ha vista l'ultima volta, e la ricarica a ogni avvio: è quella che dà i nomi al pannello e alla griglia del data dial. Si aggiorna da sola a ogni lettura o scrittura e quando scegli una memoria sullo strumento.

| Nel menu ⋯ | Che cosa fa |
| --- | --- |
| **Aggiorna la copia: leggi tutta la memoria (circa 3 minuti)** | Rilegge tutta la memoria USER. Utile se hai cambiato molte cose sullo strumento senza l'app. |
| **Apri la copia dello strumento come libreria** | La apre in una linguetta, per guardarla o salvarla con nome. |

### La copia di sicurezza

Prima della prima scrittura nello strumento (Store da un editor o dal Catalogo, trasmissione di banchi o di una selezione) l'app apre **Prima di scrivere nello strumento**: legge tutta la memoria (circa 3 minuti) e la salva come **copia di sicurezza**, un file di libreria nella cartella delle librerie (`Copia S90 ES` con data e ora) che poi non cambia più. Si apre dal Librarian come ogni libreria. **Continua senza copia** scrive lo stesso; **Le copie le faccio da me: non chiederlo più** spegne la domanda. Dopo la prima copia salvata la domanda non torna.

Di serie il Librarian **parte dalla copia dello strumento**: la linguetta si chiama **Strumento (ultima lettura)** e a sinistra c'è la data della lettura. Lo strumento potrebbe essere cambiato da allora (modifiche fatte senza l'app): **Verifica con lo strumento** rilegge la memoria (circa 3 minuti) e aggiorna nella copia **solo le posizioni cambiate**, dicendo quante sono. Finché non la modifichi, la copia non chiede di essere salvata.

## Altri comandi del menu ⋯

| Comando | Che cosa fa |
| --- | --- |
| **Esporta i nomi (.txt)…** | Un elenco di testo delle posizioni e dei nomi. |
| **Esporta una instrument definition Cakewalk/SONAR (.ins)…** | I nomi delle voci utente per Cakewalk e SONAR. |
| **All'avvio**: **Lo strumento all'ultima lettura** (di serie), **Libreria nuova vuota**, **Riapri l'ultima libreria** | Che cosa fa il Librarian all'avvio dell'app. |
