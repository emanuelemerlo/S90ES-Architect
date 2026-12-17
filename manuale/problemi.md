# Risoluzione dei problemi

Per quasi tutti i problemi di comunicazione il primo passo è il [monitor MIDI](impostazioni.md#monitor-midi): dice se i messaggi partono e se lo strumento risponde.

## L'app non trova lo strumento

```mermaid
flowchart TD
    A([Offline]) --> B{Lo strumento è acceso<br/>e il cavo collegato?}
    B -- no --> B1[Collega il cavo, accendi lo strumento,<br/>poi Aggiorna elenco]
    B -- sì --> C{"Le porte dello strumento<br/>sono nell'elenco?"}
    C -- no --> C1["Controlla il driver USB-MIDI<br/>o l'interfaccia MIDI"]
    C -- sì --> D{"Sullo strumento MIDI IN/OUT<br/>corrisponde al cavo?"}
    D -- no --> D1["UTILITY › F5 MIDI › SF4 OTHER<br/>MIDI IN/OUT = USB o MIDI"]
    D -- sì --> E{"Device Number uguale<br/>nell'app e nello strumento?"}
    E -- no --> E1["UTILITY › F5 MIDI › SF1 CH › DeviceNo<br/>e lo stesso nell'app"]
    E -- sì --> F[Prova collegamento e guarda il monitor MIDI]
```

| Sintomo | Causa probabile | Che cosa fare |
| --- | --- | --- |
| L'elenco delle porte è vuoto | Driver mancante o cavo scollegato | Installa il driver USB-MIDI di Yamaha, ricollega, **Aggiorna elenco**. |
| Le porte ci sono ma **Prova collegamento** non riceve risposta | Porte scambiate, MIDI IN/OUT dello strumento sull'altra presa, Device Number diverso | Usa **Trova l'S90 ES**; controlla le impostazioni dello strumento. |
| Un'altra applicazione usa le porte | Su Windows, di solito, una porta MIDI si apre da un programma alla volta | Chiudi l'altra applicazione (sequencer, altri editor). |

## Lo strumento risponde, ma una lettura non arriva

| Sintomo | Causa | Che cosa fare |
| --- | --- | --- |
| **Leggi dallo strumento** non legge niente | Lo strumento manda l'edit buffer solo **per il modo in cui si trova** | Porta lo strumento nel modo del suono (o usa **Modo …** nell'editor), poi rileggi. |
| Il drum kit non arriva | Lo strumento lo manda solo quando **un kit è scelto** | Premi [DRUM KITS] sullo strumento e scegli un kit, o usa **Scegli un kit…**. |
| Le voci PLG non si ricevono | Le schede PLG non rispondono alla richiesta di dati | È un limite dello strumento. |
| Trasferimenti lunghi si interrompono o perdono dati | Lo strumento non fa in tempo a elaborare i blocchi | Aumenta **Intervallo tra messaggi SysEx** in [Collegamento MIDI](collegamento.md#la-finestra-collegamento-midi). |
| Una ricezione o una trasmissione non parte | Il MIDI Player sta suonando | Ferma il player, poi riprova. |

## L'indicatore dice «Online · instabile»

Alcune richieste sono rimaste senza risposta o sono arrivati dati incompleti. L'app spegne le scritture nella memoria dello strumento finché la comunicazione non torna stabile; ascolto, invio all'edit buffer e ricezione restano.

- Controlla il cavo e prova un'altra presa USB (meglio senza hub).
- Aumenta l'**Intervallo tra messaggi SysEx**.
- Se devi davvero scrivere, la conferma dello Store o della trasmissione permette di forzare **solo per quella volta**: dopo la scrittura l'app rilegge e ti dice se è andata bene.

## L'app non segue quello che faccio sullo strumento

| Sintomo | Spiegazione |
| --- | --- |
| Cambio modo sullo strumento e l'app non cambia subito | Lo strumento non trasmette il cambio di modo. L'app se ne accorge dal programma che arriva e rilegge dopo un attimo. |
| In MASTER cambio master e l'app tarda | Lo strumento non trasmette niente: l'app ricontrolla ogni 3 secondi, solo quando è in primo piano e non mentre suoni. |
| Premo MASTER e l'app non cambia subito | Se il master richiama il programma già scelto lo strumento non trasmette niente: l'app se ne accorge al controllo successivo, entro 3 secondi. |
| Premo un tasto di modo e lo strumento non risponde | Capita se lo strumento sta inviando dati all'app in quel momento: premi di nuovo il tasto. |
| Il pannello mostra nomi vecchi | La copia dello strumento non sa delle modifiche fatte senza l'app: nel Librarian, ⋯ › **Aggiorna la copia**. |
| MUTE, EFFECT BYPASS, MEF fatti sullo strumento non si vedono | Lo strumento non li trasmette. |
| Niente segue lo strumento | Controlla **Segui lo strumento** in Collegamento MIDI. Durante la riproduzione del MIDI Player le letture sono sospese. |

## Il MIDI Player

| Sintomo | Che cosa fare |
| --- | --- |
| Non si sente niente | Lo strumento è collegato? Il modo è giusto per il brano? Prova i **Suoni del brano** su **GM**. |
| Le parti hanno suoni sbagliati con il mio Multi | Accendi **Ignora i cambi di programma del file**. |
| Resta una nota appesa | **Panic**. |
| L'arpeggio non va a tempo | Accendi **Invia il MIDI Clock** e imposta sullo strumento MIDI Sync = MIDI. |

## Scritte troppo piccole (schermi 4K)

Apri **⚙ › Impostazioni dell'applicazione… › Dimensione** e scegli una misura più grande (125%–250%), poi **Riavvia ora**. Di serie la dimensione è **Automatica**: su un 4K senza ridimensionamento del sistema l'app parte già al 150%. Se la variabile d'ambiente `QT_SCALE_FACTOR` è impostata, comanda lei e la scelta è disattivata.

## Librerie non salvate dopo un blocco

Se l'app si è chiusa male, alla partenza successiva propone di **riaprire** le librerie che avevano modifiche non salvate (vedi [Librarian](librarian.md#modifiche-non-salvate-e-recupero)). **Scarta** cancella le copie di recupero.

## Segnalare un problema

Dal menu ⚙ (o da **Informazioni**) scegli **Segnala un problema…**:

![Segnala un problema](img/segnalazione.png){ .schermata }

1. Scrivi **che cosa è successo**, e se puoi **come farlo accadere di nuovo** e **che cosa ti aspettavi**.
2. Versione dell'app, sistema e ultime righe del log della sessione si aggiungono da soli (si possono togliere).
3. **Apri su GitHub** apre nel browser la pagina della segnalazione già compilata sul [progetto](https://github.com/emanuelemerlo/S90ES-Architect/issues): controllala e premi *Submit new issue*. Serve un account GitHub (gratuito); senza, **Invia per email** apre il tuo programma di posta con la segnalazione già scritta, indirizzata a [software@emanuelemerlo.it](mailto:software@emanuelemerlo.it). C'è anche **Copia la segnalazione**, per mandarla come preferisci.

Per un problema con lo strumento serve anche tutto il log della sessione:

1. In [Impostazioni](impostazioni.md#log) accendi **Scrivi nel log ogni messaggio MIDI**.
2. Ripeti l'operazione che non va.
3. **Apri la cartella dei log** e trascina il file della sessione nella pagina di GitHub (quello della sessione in corso si allega meglio con **Salva il log di questa sessione…**).

## Licenza

S90ES Architect è gratuito per uso non commerciale, con la licenza [PolyForm Noncommercial 1.0.0](https://github.com/emanuelemerlo/S90ES-Architect/blob/main/LICENSE): puoi usarlo, copiarlo e modificarlo per scopi personali, di studio, di hobby e senza fini di lucro. Il testo completo è in **Informazioni › Licenza**.

![Licenza](img/licenza.png){ .schermata }
