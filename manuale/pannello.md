# Tastiera (pannello dello strumento)

La scheda **Tastiera** riproduce il pannello dell'S90 ES: stessi gruppi, stessi nomi, stesse luci. Ciò che fai qui arriva allo strumento come se premessi i suoi tasti, e ciò che fai sullo strumento si vede qui, nei limiti di quello che lo strumento trasmette.

![Il pannello](img/pannello.png){ .schermata }

!!! note "Proporzioni"
    Le scritte del pannello vero sono minuscole rispetto alla tastiera. Nell'app la zona dei comandi è un po' più grande, per leggerla e toccarla comodamente; l'ordine e i gruppi restano quelli dello strumento. Per vedere un dettaglio c'è la **lente d'ingrandimento** (sotto il pannello e nelle Impostazioni).

## Che cosa fa ogni controllo

Lo strumento trasmette poco: quando cambi qualcosa sullo strumento, spesso l'app deve **rileggerlo**. La tabella dice che cosa succede in ogni direzione.

| Controllo | Dall'app allo strumento | Dallo strumento all'app |
| --- | --- | --- |
| Tastiera, pitch bend, modulation | Note, Pitch Bend, Modulation | I tasti e le rotelle si muovono |
| [VOICE] [PERFORM] [MULTI] [MASTER] | Cambio di modo, poi l'app rilegge che cosa è scelto | Lo strumento non trasmette il cambio di modo: l'app se ne accorge dal programma che arriva e rilegge |
| Banchi, Group [A]–[H], Number [1]–[16], data dial, [INC/YES] [DEC/NO], [DRUM KITS] | Scelta del programma: Bank Select e Program Change (in MASTER il numero del master) | Il display mostra nome e posizione |
| Cursori PAN/SEND, TONE, ASSIGN | Gli stessi controller dello strumento | Il cursore segue quello dello strumento |
| Cursori ARP FX, EQ, VOLUME e Tempo | Il parametro della patch nel modo in uso | Il cursore mostra il valore della patch e segue lo strumento |
| [ARPEGGIO] | Accende e spegne l'arpeggio della voce, del kit, della performance o del multi | Lo strumento non lo trasmette: l'app lo ricontrolla ogni secondo e mezzo |
| [MUTE] e tasti numerici | In PERFORM e MULTI zittiscono e riattivano le parti | Il mute fatto sullo strumento non si vede |
| [TRACK SELECT] e tasti numerici | Scelgono il canale della tastiera dell'app; in MULTI la parte da suonare | Lo strumento tiene il suo TRACK SELECT; un cambio fatto sullo strumento non si vede |
| MEF, [EFFECT BYPASS], [MASTER VOLUME] | Non hanno un messaggio MIDI: si usano sullo strumento | — |
| [EDIT] [JOB] [STORE] [COMPARE], [F1]–[F6], [SF1]–[SF5], cursori, [EXIT] [ENTER] | Comandano l'**editor dell'app** (vedi [Modo EDIT](#modo-edit)) | — |
| [FILE], [REMOTE], [TRACK SELECT], comandi di riproduzione | Solo informativi: sullo strumento servono a funzioni che nell'app sono altrove | — |

## Scegliere un programma

Come sullo strumento: **banco**, poi **Group** (A–H) e **Number** (1–16). Il display mostra la posizione e il nome, per esempio `PRE1:001(A01)`.

Il **data dial** si usa in più modi:

| Gesto | Effetto |
| --- | --- |
| Rotella del mouse sopra la manopola | Un programma per scatto |
| Trascinamento in verticale (su = avanti) | Scorre i programmi; il cambio parte quando ti fermi |
| Clic sulla manopola | Apre la **griglia** con tutti i suoni del banco |

![La griglia dei suoni](img/pannello-griglia.png){ .schermata }

La griglia è disposta come sullo strumento: colonne A–H, righe 1–16. Puoi cambiare banco in alto, cercare per nome, segnare i **preferiti** con la stella e vedere **Solo preferiti** di tutti i banchi. Un clic (o tocco) sceglie il suono e lo manda allo strumento, e la griglia resta aperta per provarne altri; il **doppio clic** sceglie e chiude. Da tastiera: frecce e Spazio per provare, Invio per scegliere e chiudere. In basso, **Frase** fa suonare all'app una breve frase dopo ogni suono provato, utile quando niente è in riproduzione: Categoria, Lenta, Veloce o Accordi, oppure Nessuna se suoni tu sullo strumento. È la stessa impostazione dell'anteprima del catalogo; ▶ Riascolta ripete la frase. Mentre suona un brano la frase tace. Nei banchi dei drum kit le categorie non compaiono: valgono per le voci degli strumenti. Lo stesso vale quando scegli la voce di una parte negli editor.

Sotto i banchi c'è la riga delle **categorie** (Ap, Kb, Or…; passandoci sopra si legge il nome esteso) e la scelta di **dove cercare**:

- **Questo banco**: i suoni che non corrispondono alla categoria o alla ricerca si attenuano ma restano al loro posto, così la griglia resta quella dello strumento;
- **Tutti i banchi**: si vedono solo i suoni trovati, da tutti i banchi, con il banco davanti al codice (per esempio tutti i pianoforti acustici, da PRE1 a GM); con **Tutte** le categorie e nessuna ricerca si vedono tutti i suoni. In alto c'è il numero dei suoni; se non stanno tutti nella finestra, in basso compare **Altri sotto: scorri**.

Categoria e ricerca valgono anche in **Solo preferiti**. Alla riapertura la griglia riparte senza filtri.

![I pianoforti acustici di tutti i banchi](img/pannello-griglia-categoria.png){ .schermata } In PERFORM, MULTI e MASTER la griglia mostra le memorie del modo con i loro nomi, presi dalla [copia dello strumento](concetti.md#nellapp).

[CATEGORY SEARCH] apre la stessa griglia, già filtrata sulla categoria del suono scelto e su **Tutti i banchi**.

```mermaid
sequenceDiagram
    actor Tu
    participant App as Pannello
    participant S90 as S90 ES
    Tu->>App: scegli USER1, A, 5
    App->>S90: Bank Select (MSB 63, LSB 8)
    App->>S90: Program Change 4
    App-->>Tu: display USER1:005(A05) e nome
    Note over App,S90: dopo un attimo l'app rilegge che cosa è scelto<br/>e carica il suono nell'editor
```

## I modi

Quando cambi modo dall'app, allo strumento arriva solo il cambio di modo: lo strumento torna sul programma che aveva scelto l'ultima volta in quel modo. Per questo il display dell'app dice **Lettura dallo strumento…** finché non l'ha riletto, poi mostra il programma vero. Offline mostra l'ultimo programma che l'app ricorda per quel modo.

- **VOICE**: voci e drum kit. Il display mostra banco, posizione e nome.
- **PERFORM**: il nome ha la categoria davanti, come sullo strumento (`Co:PianoMarvl`), e la posizione `USER:001(A01)`.
- **MULTI**: i 64 multi della memoria.
- **MASTER**: oltre a MASTER si accende anche il LED del modo che il master richiama (VOICE o PERFORM), e il display mostra che cosa richiama, per esempio `Voice:PRE1:001(A01)`, con il numero del master.

Cambiando master sullo strumento, lo strumento non trasmette niente: finché lo strumento è in MASTER, l'app ricontrolla il master ogni secondo e mezzo.

## I cursori (Control slider)

I quattro cursori cambiano funzione con i tasti a sinistra, come stampato sul pannello: **PAN/SEND**, **TONE**, **ASSIGN**, **ARP FX**, **MEF**, **EQ**, **VOLUME**.

- **ASSIGN** e **MEF** sullo strumento si scelgono premendo insieme due tasti; una linea con le frecce li unisce. Nell'app fai clic sulla **scritta** o sulla **linea**.
- **Doppio clic** (o doppio tocco) su un cursore: torna a metà.
- Dove lo strumento non ha un messaggio (MEF, EQ in VOICE) il cursore si muove ma l'app avvisa che non manda niente.
- Gli slider dello strumento non sono motorizzati: l'app mostra il **valore del suono**, che può essere diverso dalla posizione fisica dello slider finché non lo muovi. Un cursore con la **riga centrale grigia** ha un valore che l'app non conosce ancora: lo impara quando legge il suono o quando muovi lo slider (sullo strumento o nell'app). **MASTER VOLUME** agisce solo sull'audio dello strumento e non trasmette niente: la sua posizione nell'app è solo indicativa.

## TRACK SELECT

Con [TRACK SELECT] acceso, i tasti numerici 1–16 scelgono il **canale della tastiera dell'app**. Lo strumento non cambia: il suo TRACK SELECT resta indipendente, così le due tastiere non si disturbano. Il canale scelto vale in **MULTI**: in VOICE e PERFORM lo strumento ascolta solo il suo canale di ricezione di base, e la tastiera dell'app (con le frasi di prova del catalogo) resta lì. In **MULTI** è la parte che suoni, e il mixer la evidenzia; se quella parte riceve su un altro canale suona la parte che riceve su quel canale, e il messaggio sotto il pannello lo dice. Con un brano aperto nel [MIDI Player](player.md) la tastiera mostra anche le note che il brano suona su quel canale. Il LED acceso indica il canale scelto. [TRACK SELECT] e [MUTE] si escludono, come sullo strumento. All'avvio l'app legge i canali dello strumento (Utility › MIDI): la ricezione di base per i cambi di programma, la trasmissione della tastiera per le note; TCH sul display è il canale delle note.

## MUTE

In **PERFORM** e **MULTI**, con [MUTE] acceso, i tasti numerici zittiscono e riattivano le parti: LED acceso = la parte suona.

[UTILITY] apre le [impostazioni dello strumento](impostazioni.md#impostazioni-dello-strumento), come sullo strumento; il display mostra «Impostazioni dello strumento». Scegli un altro modo per tornare a suonare.

I LED hanno i due colori dello strumento: **verdi** quelli dei modi (VOICE, PERFORM, MULTI), dei banchi, dei gruppi A–H e delle funzioni dei control slider; **arancioni** tutti gli altri (MASTER, UTILITY, FILE, EDIT, JOB, STORE, REMOTE, EFFECT BYPASS, ARPEGGIO, CATEGORY SEARCH, TRACK SELECT, MUTE/SOLO e i tasti 1–16).

![MUTE in PERFORM](img/pannello-mute.png){ .schermata }

L'app usa il mute dell'editor della performance o del multi: manda il volume della parte a 0 e poi lo rimette, senza cambiare i dati salvati. Serve l'editor con **Dal vivo** acceso; se è vuoto, l'app legge prima la patch dallo strumento.

## Modo EDIT

Il pannello comanda anche l'editor dell'app: quello che scegli qui si vede nella scheda **Editor**, e viceversa.

Premendo [EDIT] il display mostra subito il primo parametro della pagina, con il suo valore: le frecce del cursore scelgono il parametro, il data dial e [DEC/NO] [INC/YES] ne cambiano il valore, [F1]–[F6] cambiano pagina. [EDIT] di nuovo, con il suono modificato, fa sentire l'originale ([COMPARE]).

![Il pannello in modo EDIT](img/pannello-edit.png){ .schermata }

| Tasto | Effetto |
| --- | --- |
| [EDIT] | Entra ed esce dal modo EDIT. Se l'editor è vuoto e lo strumento è collegato, legge il suono dallo strumento. Con il suono modificato, fa da [COMPARE] come sullo strumento. |
| [EXIT] | Spegne COMPARE, poi esce da EDIT. |
| [F1]–[F6] | Pagine (Common, oppure Element, tasto o parte): i titoli sono nella riga in basso del display. |
| [SF1]–[SF5] | Primo parametro del gruppo 1–5 della pagina. |
| [INFORMATION] | Il display spiega il parametro scelto, in pagine: la prima con nome, valore, valore prima delle modifiche e, per i valori numerici, intervallo e predefinito; le altre con la descrizione. Il data dial e DEC/INC girano pagina (in alto «1/3»), le frecce del cursore passano a un altro parametro con le informazioni aperte; qualsiasi altro tasto torna alla pagina. |
| Cursori | Parametro precedente o successivo. |
| Data dial, [INC/YES] [DEC/NO] | Cambiano il parametro scelto. |
| [COMMON] e Number 9–12 | Livello Common o Element, parte, zona 1–4. |
| [STORE] | Apre lo Store dell'editor. |

Fuori dal modo EDIT [F1]–[F6] e [INFORMATION] non entrano in EDIT da soli: la riga in basso dell'app dice a cosa servono. In VOICE, PERFORM e MULTI [SF1]–[SF5] scelgono il tipo di arpeggio, come sullo strumento: ognuno richiama il tipo assegnato a quel tasto nella Voice, Performance o Multi (ARP1–ARP5). Nel display la nota ♪ segna i tasti con un tipo assegnato e quello in uso è evidenziato. Il tipo va nell'edit buffer dello strumento e non conta come modifica: per tenerlo si memorizza con STORE. I tipi si assegnano ai tasti nell'editor, pagina Arpeggio.

Fuori dal modo EDIT, scegliere un programma dal pannello fa rileggere all'editor il suono dallo strumento, se quello aperto non ha modifiche.

## Offline

Offline tasti, cursori e manopola si muovono e si accendono ma **non suonano**, e un'etichetta lo dice. Il pannello serve comunque per esplorare e per comandare l'editor.
