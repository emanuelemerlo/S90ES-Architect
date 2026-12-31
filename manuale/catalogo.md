# Catalogo Suoni

Il **Catalogo Suoni** mette in un unico archivio tutti i suoni dei tuoi file, anche se sono sparsi in decine di librerie e cartelle. Lo cerchi come un elenco unico, ascolti i suoni sullo strumento e porti quelli che ti servono in una libreria o direttamente nello strumento.

![Il Catalogo Suoni](img/catalogo.png){ .schermata }

## Riempire il catalogo

```mermaid
flowchart LR
    subgraph U[Tu]
        A([Inizio]) --> B["Importa una cartella…"]
        B --> C[Scegli la cartella con le tue librerie]
        E[Controlla la proposta: pacchetti, nomi, file da includere] --> F[Importa]
    end
    subgraph AP[App]
        D["Esamina i file: formati, suoni, documenti<br/>e propone un pacchetto per libreria"]
        G["Copia i file nell'archivio<br/>e calcola un'impronta per ogni suono"]
        H[Salta i file identici già importati]
    end
    C --> D --> E
    F --> G --> H --> Z([Suoni nel catalogo])
```

1. **Importa una cartella…** e scegli la cartella con le tue librerie (anche con sottocartelle).
2. L'app propone un **pacchetto** per ogni libreria trovata: puoi cambiarne il nome ed escludere pacchetti o singoli file.
   Se lo stesso file, identico byte per byte, è in più sottocartelle (per esempio la stessa libreria copiata due volte), un avviso lo dice e di ogni gruppo è selezionata **una copia sola**: quella del pacchetto con più documenti, a parità quella meno in profondità. **Scegli…** mostra i gruppi e ti fa decidere quale importare, almeno uno per gruppo; **Uno per gruppo** e **Importa tutti** cambiano la scelta in blocco. Nell'elenco dei file, i doppioni dicono «identico ad altri N». Un pacchetto rimasto senza file di suoni non si importa: nemmeno i suoi documenti, così nel catalogo non nascono cartelle con i soli manuali.
3. **Importa**. I file vengono copiati nell'**archivio** del catalogo, quindi restano disponibili anche se sposti o cancelli gli originali. I file identici già presenti si saltano.

I **documenti** che accompagnano una libreria (note, elenchi in PDF o testo) vengono importati con lei e si aprono dal pannello dei dettagli.

L'archivio è nella cartella `Documenti/S90ES Architect/Catalogo suoni`, oppure in quella scelta in [Impostazioni](impostazioni.md): solo per te o per tutti gli utenti del computer.

## Lo stesso suono, più volte

Il catalogo calcola per ogni suono un'**impronta** dei parametri che contano per il suono, e la usa per due cose:

- **Copie**: lo stesso suono, con gli stessi parametri, in librerie o posizioni diverse, anche con nomi diversi. Con **Una riga per suono** acceso, le copie appaiono in una riga sola; la colonna **Copie** dice quante sono e un clic mostra dove si trovano.
- **Versioni**: suoni con lo stesso nome ma parametri diversi. Il gruppo appare in una riga che si apre (**Espandi versioni** / **Comprimi versioni**); la prima è la versione di riferimento e per ogni altra il catalogo dice in che cosa differisce.

L'impronta ignora i byte che non cambiano il suono: una voce passata dallo strumento è riconosciuta come la stessa dell'originale anche se lo strumento ha azzerato valori non usati.

## Cercare

| Strumento | Uso |
| --- | --- |
| **Ricerca** | Nome, commento, libreria, categoria. |
| **Librerie** (a sinistra) | **Tutti i suoni**, oppure una libreria importata, con il numero di suoni e di documenti. **Cerca una libreria…** le filtra per nome. |
| **Categorie** | Quali categorie e sottocategorie vedere. |
| **Filtri di visualizzazione** (a destra) | Origine (S90 ES o **adattati** da altri modelli), valutazione, **Preferiti**, **Commentati**. **Azzera tutto** li toglie. |
| Intestazioni delle colonne | Ordinano per nome, categoria, libreria, posizione, copie, origine. |

Un suono **adattato** viene da un altro modello della famiglia (per esempio il Motif ES) ed è stato convertito per l'S90 ES: l'etichetta dice da dove.

## Ascoltare e usare un suono

I pulsanti dell'**Anteprima**, sopra l'elenco, decidono che cosa succede quando scegli un suono. Il suono va all'edit buffer dello strumento: non si memorizza nulla. Se lo strumento non è nel modo Voice, l'app ci passa prima, perché solo lì il suono si sente.

| Pulsante | Che cosa succede |
| --- | --- |
| **Spenta** | Nulla: scegliere un suono non manda niente allo strumento. |
| **Solo invio** | Il suono va allo strumento e lo provi sulla tastiera. |
| **Categoria** | L'app suona la frase adatta alla categoria, come **Ascolta**. |
| **Lenta** | Poche note legate e l'ultima tenuta, circa 3 secondi: per attacco, timbro e coda. |
| **Veloce** | Un'ottava su e giù in semicrome, circa 2 secondi: per la risposta sulle note rapide. |
| **Accordi** | Do, La minore, Fa, Sol e di nuovo Do: per pad, archi e strati. |

Con una frase scelta basta scorrere l'elenco con le frecce e ascoltare, senza toccare lo strumento; **▶ Riascolta**, **Ascolta** o la **barra spaziatrice** la fanno risentire senza rimandare il suono. Toccando un altro pulsante mentre una frase suona, riparte subito quella nuova. I bassi suonano due ottave sotto e negli accordi solo la fondamentale; i drum kit suonano sempre il loro ritmo. La scelta resta per le volte successive.

Se il suono ha l'**arpeggio acceso**, al posto della frase l'app tiene gli accordi Do, La minore, Fa e Sol, una battuta ciascuno al tempo dell'arpeggio del suono, cambiandoli sul battere: così l'arpeggio resta a tempo (per bassi e drum kit una sola nota). Vale anche per la griglia dei suoni del pannello, dove la frase parte appena l'app ha riletto il suono dallo strumento, circa un secondo dopo il clic.  In MASTER vale l'arpeggio del programma che il Master richiama, se è una memoria USER presente nella copia della memoria dello strumento; per i preset l'app non lo sa e suona la frase normale.

### Provare i suoni sul tuo brano

Nel [MIDI Player](player.md), accanto a ogni canale c'è **Prova**: apre il catalogo con in cima la fascia «Prova suoni sul canale N di «brano»». Da lì ogni suono che scegli suona su quel canale del brano, anche mentre il brano va avanti, senza scrivere nulla nella memoria dello strumento. Lo strumento passa a MULTI se serve: il suono va alla parte del Multi di quel canale. Con **‹ ›** cambi canale. Con il brano in riproduzione le frasi di prova tacciono. Si provano le voci normali; i drum kit no (sullo strumento una parte si può solo assegnare a un kit che c'è già).

- **Tieni questo suono…** (a brano fermo) lo scrive in una posizione USER, dopo conferma: è l'unica scrittura. Poi la parte lo usa. Per tenerlo, memorizza il Multi o salva l'impostazione del brano.
- **Torna al suono di prima** rimanda il Multi com'era prima delle prove.
- **Torna al player** riporta al brano; **Fatto** chiude la fascia e il catalogo torna all'anteprima di sempre.

Nel pannello dei dettagli del suono scelto:

| Comando | Che cosa fa |
| --- | --- |
| **Ascolta** | Manda il suono all'edit buffer e suona la frase scelta nell'Anteprima; con **Spenta**, **Solo invio** o **Categoria**, una breve frase adatta alla categoria (melodia per pianoforte e organo, accordi per la chitarra, accordi lunghi per archi e pad, un giro di basso, un ritmo per i drum kit). |
| **Scrivi nello strumento…** | Lo memorizza in una posizione USER, dopo conferma. |
| **Modifica** | Apre una copia nel Voice Editor o nel Drum Kit Editor; il catalogo non cambia. |
| **Aggiungi alla libreria** | Lo mette nella libreria aperta nel Librarian, nella posizione che scegli (è proposta la prima libera). |
| **Valutazione**, **Preferito**, **Commento** | Le tue note sul suono, usate anche dai filtri. |

### Più suoni insieme

Scegli più suoni (++ctrl++ + clic, ++shift++ + clic, ++ctrl+a++) e usa **Aggiungi a una libreria…**. La finestra mostra la **griglia del banco** (USER1 o USER2, con quante posizioni libere ha ciascuno):

- la libreria di destinazione è nel titolo e nella casella **Nella libreria**, bordata di colore; quella attiva nel Librarian è segnata **attiva**;
- le posizioni **libere** sono verdi (anche quelle con *Init Voice*);
- i suoni vanno nelle **posizioni libere** dalla prima in avanti: ogni casella di destinazione mostra il numero e il nome del suono;
- **tocca una casella** per partire da lì; con **Di seguito, sostituendo** i suoni prendono le posizioni una dopo l'altra anche se occupate (in arancione), e finito il banco continuano nel successivo;
- con un solo suono basta toccare la posizione voluta;
- sostituire posizioni occupate chiede **conferma**; Annulla nel Librarian le riporta.

L'origine di ogni suono può finire nel commento. La finestra si usa allo stesso modo con mouse, tastiera, dito o penna.

![Aggiungi a una libreria](img/catalogo-aggiungi.png){ .schermata }

```mermaid
sequenceDiagram
    actor Tu
    participant Cat as Catalogo
    participant Lib as Librarian
    participant S90 as S90 ES
    Tu->>Cat: selezioni un suono
    Cat->>S90: Bulk Dump verso l'edit buffer
    Tu->>S90: suoni la tastiera
    Tu->>Cat: Aggiungi a una libreria… (più suoni)
    Cat-->>Tu: anteprima delle posizioni
    Tu->>Cat: conferma
    Cat->>Lib: i suoni nelle posizioni scelte
    Note over Lib: poi Trasmetti allo strumento,<br/>quando vuoi
```

## Raccolte

Una **raccolta** è una tua scelta di suoni da librerie diverse, senza limiti e nell'ordine che vuoi, per esempio «Live 2027» o «Pad». Si crea con **Nuova raccolta…** e si riempie con **Metti in una raccolta ▾** o trascinando i suoni sulla raccolta. L'ordine della raccolta è l'ordine che avranno nei banchi quando la metti in una libreria. Eliminare una raccolta non elimina i suoni.

## Consolidare il catalogo

Lo stesso file importato da più cartelle (per esempio un pacchetto copiato due volte) moltiplica le copie dei suoni senza aggiungere niente. **Consolida…**, sotto l'elenco delle librerie, mostra i file **identici byte per byte** presenti più volte, a gruppi; lo stesso comando compare nella finestra **Dove si trova** quando alcune copie del suono vengono da file così.

- Di ogni gruppo è proposto di tenerne uno (il pacchetto con più documenti, poi quello importato per primo) e di togliere gli altri; cambi la scelta con le caselle, ma almeno un file per gruppo resta. **Scelta proposta** e **Tieni tutti** rimettono la scelta.
- Ogni riga dice da quale cartella era stato importato il file; passandoci sopra, dove sta nel catalogo.
- I file che hanno in comune solo alcuni suoni non si toccano mai: solo i file identici.
- **Sposta nel cestino** li toglie dal catalogo. Se un pacchetto resta senza file, i suoi documenti identici a quelli che restano altrove lo seguono, e il pacchetto sparisce dall'elenco; le cartelle rimaste vuote vanno nel cestino con i file.
- Preferiti, valutazioni, commenti e raccolte non si perdono: i suoni sono gli stessi della copia che resta.

### Il cestino

**Cestino…** elenca ogni consolidamento con la data, quanti file e suoni ha tolto e quando si cancellerà. **Rimetti** riporta file, cartelle e pacchetti com'erano; **Svuota il cestino** cancella tutto subito, dopo conferma. Senza fare niente, il cestino si svuota da solo dopo **60 giorni**: la durata si sceglie in **Impostazioni › Catalogo suoni › Cestino** (30, 60, 90 o 180 giorni).

## Controllare il catalogo

A ogni apertura l'app controlla in sottofondo che i file del catalogo ci siano nella sua cartella. Se il catalogo è stato copiato da un altro computer o da un'altra cartella e la copia è incompleta, in cima alla pagina compare un avviso. **Controlla il catalogo…** (anche dal pulsante sotto Consolida e Cestino) mostra i file **mancanti**, quelli **con un'altra dimensione** e quelli nella cartella che il catalogo non conosce.

- **Cerca in una cartella…**: indica dove sono gli originali, per esempio la copia del catalogo sull'altro computer o un disco di backup. I file si riconoscono dal contenuto, anche con altri nomi, e si rimettono al loro posto.
- **Togli dal catalogo…**: toglie le voci dei file mancanti, con i loro suoni. Finiscono nel cestino del catalogo e si possono rimettere.
- I file che il catalogo non conosce restano dove sono; per aggiungerli, importali.

## Aggiornare una libreria: versioni e varianti

Se importi di nuovo una cartella già nel catalogo (stessa cartella d'origine o libreria con lo stesso nome), l'app lo riconosce. Se nulla è cambiato lo dice e non importa niente. Se qualcosa è cambiato, nella proposta indica quanti file sono cambiati, quanti sono nuovi e quali **non ci sono più** nella cartella, e ti fa scegliere:

- **Nuova versione** (proposta di solito): sostituisce la versione nel catalogo. Tra i suoni compare solo l'ultima; la precedente resta nella cronologia della libreria.
- **Variante**: una libreria a sé accanto all'originale, con un nome tuo (per esempio una scaletta per il live). Compaiono tutte e due.
- **Libreria separata**: nessun legame; si importano solo i file che nel catalogo non ci sono ancora.

I file spariti dalla cartella d'origine non fanno parte della nuova versione: l'app li elenca alla fine dell'importazione, e restano nella versione precedente. I file identici tra le versioni sono salvati una volta sola.

Una libreria con più versioni ha sotto il nome il distintivo **N versioni**; una variante ha **variante di «…»**. Un clic apre la cronologia, dalla più recente: per ogni versione la data, da dove viene, cosa cambia rispetto alla precedente (suoni aggiunti, modificati e tolti, con i nomi a richiesta; un file in più con gli stessi suoni, per esempio la stessa libreria in un altro formato, non conta come modifica) e una **nota** tua, per ricordare a cosa serve. Da qui puoi **mostrare i suoni** di una versione precedente, **renderla attuale** di nuovo o **eliminarla**.

## Togliere una libreria

Il pulsante **Togli la libreria dal catalogo**, sulla riga della libreria a sinistra, la rimuove con i suoi suoni e documenti dall'archivio, insieme alle versioni precedenti; le varianti restano. I tuoi file originali non si toccano.
