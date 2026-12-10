"""Descrizioni per indirizzo (bug 17): completano app/resources/param_help.json.

Le voci di param_help.json che cercano per nome e sezione restano; queste valgono per gli indirizzi
elencati in "ids" (xx = istanza: elemento, tasto, parte o zona) e hanno la precedenza.
Fonti: Owner's Manual S90 ES (Reference) e Data List (tabelle dei Parameter Change).
Uso: python3 tools/param_help_ids.py  → riscrive le voci con "ids" in param_help.json
"""
import json
from pathlib import Path

root = Path(__file__).resolve().parent.parent
dest = root / "app" / "resources" / "param_help.json"

E = []  # (ids, en, it)


def add(ids, en, it):
    E.append((ids.split(), en, it))


# ---------------- Arpeggio (Voice, Drum, Performance, Multi, Plug-in Voice) ----------------
add("40701F 46701F 30001F 36001F 4C701F",
    "When a newly chosen arpeggio type takes over while the arpeggio is playing: realtime switches at once, measure at the start of the next bar.",
    "Quando subentra il nuovo tipo di arpeggio scelto mentre l'arpeggio suona: realtime cambia subito, measure all'inizio della battuta successiva.")
add("407020 467020 300020 360020 4C7020",
    "The note value the arpeggio notes are aligned to, and the beats the Swing is applied to.",
    "Il valore di nota su cui si allineano le note dell'arpeggio e su cui si applica lo Swing.")
add("407021 467021 300021 360021 4C7021",
    "How strongly the arpeggio notes are pulled to the quantize grid: 100% exact timing, 0% no quantize.",
    "Quanto le note dell'arpeggio vengono attirate sulla griglia: 100% tempo esatto, 0% nessuna quantizzazione.")
add("300011 360011",
    "Sends the arpeggio notes out through MIDI, so an external sound module or sequencer can play or record them.",
    "Invia le note dell'arpeggio sull'uscita MIDI, così un modulo esterno o un sequencer può suonarle o registrarle.")
add("000034",
    "In Voice mode, sends the arpeggio notes out through MIDI, so an external sound module or sequencer can play or record them.",
    "Nel modo Voice invia le note dell'arpeggio sull'uscita MIDI, così un modulo esterno o un sequencer può suonarle o registrarle.")
add("4C7014",
    "The arpeggio type of the plug-in voice.",
    "Il tipo di arpeggio della voce plug-in.")
add("4C7017",
    "Hold: on keeps the arpeggio cycling after you release the keys; sync-off keeps it running silently and the keys only unmute it.",
    "Hold: on fa continuare l'arpeggio anche dopo aver lasciato i tasti; sync-off lo fa correre in silenzio e i tasti lo rendono solo udibile.")
add("4C701D",
    "How the arpeggio uses the notes you play: sort and thru play the pattern (sorted or in playing order), direct plays only your notes, the +direct modes play both.",
    "Come l'arpeggio usa le note suonate: sort e thru suonano lo schema (in ordine o nell'ordine suonato), direct solo le tue note, le modalità +direct entrambe.")
add("4C701E",
    "Velocity of the arpeggio notes: original uses the pattern's velocities, thru follows how hard you play.",
    "Dinamica delle note dell'arpeggio: original usa quella dello schema, thru segue la forza con cui suoni.")
add("4C702A 4C702C 4C702E 4C7030 4C7032",
    "The arpeggio type recalled by this sub-function button (SF1–SF5) while the voice is selected.",
    "Il tipo di arpeggio richiamato da questo tasto (SF1–SF5) quando la voce è selezionata.")

# ---------------- Comandi rapidi (Quick Edit) e cursori ----------------
add("300034 360034 4C7034",
    "Which function row the four Control sliders take when this program is selected: pan/send, tone, assign, master EQ offset, master effect, arpeggio FX or volume.",
    "Quale fila di funzioni prendono i quattro cursori quando si sceglie questo programma: pan/mandate, timbro, assign, offset dell'EQ master, effetto master, arpeggio FX o volume.")
add("407037 467037 300037 4C7037",
    "Offset to the amplitude EG decay time of all elements, as moved with the DECAY slider: negative shorter, positive longer.",
    "Correzione del tempo di decadimento dell'inviluppo di ampiezza di tutti gli elementi, come con il cursore DECAY: negativo più corto, positivo più lungo.")
add("407038 300038",
    "Offset to the amplitude EG sustain level of all elements: negative lower, positive higher.",
    "Correzione del livello di sostegno dell'inviluppo di ampiezza di tutti gli elementi: negativo più basso, positivo più alto.")
add("407049 467049 300049 4C7049",
    "Offset to the amplitude EG attack time, as moved with the ATTACK slider: positive gives a slower, softer start.",
    "Correzione del tempo di attacco dell'inviluppo di ampiezza, come con il cursore ATTACK: positivo dà un inizio più lento e morbido.")
add("40704A 30004A 4C704A",
    "Offset to the amplitude EG release time, as moved with the RELEASE slider: positive lets the sound ring longer after the key is released.",
    "Correzione del tempo di rilascio dell'inviluppo di ampiezza, come con il cursore RELEASE: positivo fa durare di più il suono dopo aver lasciato il tasto.")
add("407039 300039",
    "Offset to the filter EG attack time of all elements: positive makes the filter open more slowly.",
    "Correzione del tempo di attacco dell'inviluppo del filtro di tutti gli elementi: positivo apre il filtro più lentamente.")
add("40703A 30003A",
    "Offset to the filter EG decay time of all elements: positive makes the tone change last longer.",
    "Correzione del tempo di decadimento dell'inviluppo del filtro di tutti gli elementi: positivo allunga il cambiamento di timbro.")
add("40703B 30003B",
    "Offset to the filter EG release time of all elements: how long the tone keeps changing after the key is released.",
    "Correzione del tempo di rilascio dell'inviluppo del filtro di tutti gli elementi: quanto continua a cambiare il timbro dopo aver lasciato il tasto.")

# ---------------- Numeri di controllo (Controller Assign) ----------------
CC_EN = "The Control Change number sent by {c}; when the S90 ES receives this number from outside it reacts as if {c} were moved. Off sends nothing."
CC_IT = "Il numero di Control Change inviato da {c}; se l'S90 ES riceve questo numero dall'esterno reagisce come se si muovesse {c}. Off non invia nulla."
for ids, en, it in [
    ("300058 360058 000036", "the ASSIGN 1 slider", "il cursore ASSIGN 1"),
    ("300059 360059 000037", "the ASSIGN 2 slider", "il cursore ASSIGN 2"),
    ("30005A 36005A 000038", "the breath controller", "il breath controller"),
    ("30005B 36005B 000039", "the second foot controller (FC2)", "il secondo pedale d'espressione (FC2)"),
    ("30005C 36005C 00003A", "the foot controller (FC1)", "il pedale d'espressione (FC1)"),
]:
    add(ids, CC_EN.format(c=en), CC_IT.format(c=it))
add("30005E 36005E 000030",
    "The S90 ES has no ribbon controller: when it receives this Control Change number it reacts as if a ribbon (RB) were used, for example to play patterns made for the Motif ES.",
    "L'S90 ES non ha il ribbon: quando riceve questo numero di Control Change reagisce come se si usasse il ribbon (RB), per esempio con suoni pensati per il Motif ES.")
add("000033",
    "The Control Change number that turns Arpeggio Hold on and off.",
    "Il numero di Control Change che accende e spegne l'Hold dell'arpeggio.")
add("00002A 00002B",
    "What the ASSIGN slider controls in the whole instrument (one destination for all programs); the slider also sends its Control Change number.",
    "Cosa controlla il cursore ASSIGN in tutto lo strumento (una sola destinazione per tutti i programmi); il cursore invia anche il suo numero di Control Change.")
add("000031",
    "What the footswitch in the ASSIGNABLE jack does: a Control Change number, or arpeggio on/off, arpeggio hold, sequence play/stop, program up/down, octave reset.",
    "Cosa fa l'interruttore a pedale nella presa ASSIGNABLE: un numero di Control Change, oppure arpeggio on/off, hold dell'arpeggio, play/stop della sequenza, programma su/giù, ritorno dell'ottava.")
add("00003B",
    "The pedal type in the SUSTAIN jack: FC3 with or without half damper, or FC4/FC5 (no half damper).",
    "Il tipo di pedale nella presa SUSTAIN: FC3 con o senza mezzo pedale (half damper), oppure FC4/FC5 (senza mezzo pedale).")

# ---------------- Sistema (Utility) ----------------
add("000000",
    "Overall output level of the instrument, before the OUTPUT jacks (the VOLUME slider still acts on top of it).",
    "Livello d'uscita generale dello strumento, prima delle prese OUTPUT (il cursore VOLUME agisce comunque in più).")
add("000001",
    "Shifts the pitch of the whole tone generator in semitones (±24): every sound plays higher or lower, whatever the source of the notes.",
    "Sposta di semitoni (±24) l'intonazione di tutto il generatore di suoni: ogni suono suona più alto o più basso, da qualunque parte arrivino le note.")
add("000012",
    "How the keyboard turns playing strength into velocity: norm is linear, soft gives more velocity with a light touch, hard needs a firmer touch, wide widens the range, fixed always sends the Keyboard Fixed Velocity.",
    "Come la tastiera trasforma la forza del tocco in velocity: norm è lineare, soft dà più velocity con un tocco leggero, hard vuole un tocco più deciso, wide allarga la gamma, fixed invia sempre la Keyboard Fixed Velocity.")
add("00000A",
    "MIDI channel on which the instrument receives in Voice and Performance mode (omni: all channels). If it differs from the channel the app sends on, the instrument does not answer the notes.",
    "Canale MIDI su cui lo strumento riceve nei modi Voice e Performance (omni: tutti i canali). Se è diverso da quello su cui l'app invia, lo strumento non risponde alle note.")
add("00002D",
    "Control Change number sent and received by the ASSIGN A knob.",
    "Numero di Control Change inviato e ricevuto dalla manopola ASSIGN A.")
add("00002E",
    "Control Change number sent and received by the ASSIGN B knob.",
    "Numero di Control Change inviato e ricevuto dalla manopola ASSIGN B.")
add("000032",
    "Control Change number that switches the arpeggio on and off, received over MIDI and sent by the [ARPEGGIO ON/OFF] button.",
    "Numero di Control Change che accende e spegne l'arpeggio, ricevuto via MIDI e inviato dal tasto [ARPEGGIO ON/OFF].")
add("000035",
    "MIDI channel on which the arpeggio notes are sent, when ARP MIDI Out Switch is on.",
    "Canale MIDI su cui escono le note dell'arpeggio, quando ARP MIDI Out Switch è acceso.")
add("000002",
    "Fine tuning of the whole instrument, in steps of 0.1 cent (about ±1 semitone).",
    "Accordatura fine di tutto lo strumento, a passi di 0,1 cent (circa ±1 semitono).")
add("000006",
    "What happens to wheels, pedals and sliders when you change program: reset returns them to their rest position, hold keeps the current values.",
    "Cosa succede a rotelle, pedali e cursori quando si cambia programma: reset li riporta a riposo, hold mantiene i valori attuali.")
add("000007",
    "Transposes the keyboard in semitones; it changes the notes the keyboard sends, also over MIDI.",
    "Traspone la tastiera di semitoni; cambia le note che la tastiera invia, anche via MIDI.")
add("000008",
    "Shifts the keyboard by octaves (also the notes sent over MIDI).",
    "Sposta la tastiera di ottave (anche le note inviate via MIDI).")
add("000009",
    "Local Control: off disconnects the keyboard from the internal sounds (it still sends MIDI). Use off with a sequencer that echoes the notes back, to avoid double notes.",
    "Local Control: off scollega la tastiera dai suoni interni (che continua a inviare MIDI). Si usa off con un sequencer che rimanda indietro le note, per evitare note doppie.")
add("00000B",
    "The MIDI channel the keyboard sends on in Voice and Performance mode; also used for bank and program changes from the panel.",
    "Il canale MIDI su cui trasmette la tastiera nei modi Voice e Performance; lo usano anche i cambi di banco e programma dal pannello.")
add("00000E",
    "Extra gain of the main OUTPUT L/R jacks: 0 dB or +6 dB.",
    "Guadagno in più delle uscite principali OUTPUT L/R: 0 dB o +6 dB.")
add("00000F",
    "Extra gain of the ASSIGNABLE OUT L/R jacks: 0 dB or +6 dB.",
    "Guadagno in più delle uscite ASSIGNABLE OUT L/R: 0 dB o +6 dB.")
add("000010",
    "Extra gain (0 or +6 dB) of each pair of individual outputs of the optional mLAN16E board.",
    "Guadagno in più (0 o +6 dB) di ogni coppia di uscite individuali della scheda opzionale mLAN16E.")
add("000011",
    "How the internal sounds respond to a breath controller: thru, soft, hard or wide curve.",
    "Come rispondono i suoni interni al breath controller: curva thru, soft, hard o wide.")
add("000013",
    "The velocity sent for every note when the velocity curve is fixed.",
    "La dinamica inviata per ogni nota quando la curva di dinamica è fixed.")
add("000014",
    "Whether a multi-part plug-in board in slot 3 reacts to GM On and XG On messages.",
    "Se una scheda plug-in multi-part nello slot 3 reagisce ai messaggi GM On e XG On.")
add("000015",
    "Bank Select on or off, in both directions: with on the S90 ES follows received bank changes and sends them from the panel.",
    "Bank Select acceso o spento, in entrambe le direzioni: con on l'S90 ES segue i cambi di banco ricevuti e li invia dal pannello.")
add("000016",
    "Program Change on or off, in both directions: with on the S90 ES follows received program changes and sends them from the panel.",
    "Program Change acceso o spento, in entrambe le direzioni: con on l'S90 ES segue i cambi di programma ricevuti e li invia dal pannello.")
add("000017",
    "How the AEG Sustain message is received: mode1 as a Parameter Change, mode2 as a Control Change.",
    "Come si riceve il messaggio AEG Sustain: mode1 come Parameter Change, mode2 come Control Change.")
add("000018",
    "With USB or mLAN, the MIDI port whose data are passed on to the MIDI OUT jack, to play a second sound module with 16 more channels.",
    "Con USB o mLAN, la porta MIDI i cui dati passano alla presa MIDI OUT, per suonare un secondo modulo con altri 16 canali.")
add("000019",
    "Which connection carries MIDI: the MIDI IN/OUT jacks, USB or mLAN (only one at a time).",
    "Quale collegamento porta il MIDI: le prese MIDI IN/OUT, USB o mLAN (uno alla volta).")
add("00001A",
    "Which system effects (reverb, chorus) the EFFECT BYPASS button switches off.",
    "Quali effetti di sistema (riverbero, chorus) spegne il tasto EFFECT BYPASS.")
add("00001B",
    "Whether the EFFECT BYPASS button also switches off the master effect.",
    "Se il tasto EFFECT BYPASS spegne anche l'effetto master.")
add("00001C",
    "Which insertion effects (internal, plug-in board) the EFFECT BYPASS button switches off.",
    "Quali effetti insertion (interni, della scheda plug-in) spegne il tasto EFFECT BYPASS.")
add("00001E",
    "Auto Load: at power-on the instrument loads the chosen files from the USB storage device into user memory.",
    "Auto Load: all'accensione lo strumento carica i file scelti dalla memoria USB nella memoria utente.")
add("00001F",
    "What the instrument shows at power-on: a performance, a voice (USER1, PRE1 or GM), the last saved program, a master or a multi.",
    "Cosa mostra lo strumento all'accensione: una performance, una voce (USER1, PRE1 o GM), l'ultimo programma memorizzato, un master o un multi.")
add("000021",
    "In Multi mode, the MIDI port a single-part plug-in board listens to (port 1 in the other modes).",
    "Nel modo Multi, la porta MIDI che ascolta una scheda plug-in single-part (porta 1 negli altri modi).")
add("000022",
    "In Multi mode, the MIDI port a multi-part plug-in board listens to (port 1 in the other modes).",
    "Nel modo Multi, la porta MIDI che ascolta una scheda plug-in multi-part (porta 1 negli altri modi).")
add("000025",
    "Input level of the A/D INPUT jacks: mic for low-level sources (microphone, guitar), line for keyboards, synths and players.",
    "Livello d'ingresso delle prese A/D INPUT: mic per sorgenti deboli (microfono, chitarra), line per tastiere, synth e lettori.")
add("000029",
    "With the mLAN16E: on also sends the audio exchanged with the computer to the main outputs, for monitoring.",
    "Con la mLAN16E: on manda anche alle uscite principali l'audio scambiato con il computer, per l'ascolto.")
EQ_BANDS = [("1", "low", "bassa"), ("2", "low-mid", "medio-bassa"), ("3", "mid", "media"), ("4", "high-mid", "medio-alta"), ("5", "high", "alta")]
for n, (band_n, en_b, it_b) in enumerate(EQ_BANDS):
    off = n * 4
    add(f"{0x2000 + off:06X}", f"Voice mode master EQ, {en_b} band: boost or cut in dB.", f"EQ master del modo Voice, banda {it_b}: aumento o taglio in dB.")
    add(f"{0x2001 + off:06X}", f"Voice mode master EQ, {en_b} band: the frequency it works around.", f"EQ master del modo Voice, banda {it_b}: la frequenza su cui agisce.")
    add(f"{0x2002 + off:06X}", f"Voice mode master EQ, {en_b} band: width of the band (Q); higher values act on a narrower range.", f"EQ master del modo Voice, banda {it_b}: larghezza (Q); valori alti agiscono su una zona più stretta.")
add("002003 002013",
    "Voice mode master EQ: shelving raises or lowers everything beyond the frequency, peaking only around it.",
    "EQ master del modo Voice: shelving alza o abbassa tutto oltre la frequenza, peaking solo intorno.")
add("002100",
    "The master effect type used for all voices in Voice mode.",
    "Il tipo di effetto master usato per tutte le voci nel modo Voice.")
add("002122",
    "Switches the master effect on or off in Voice mode.",
    "Accende o spegne l'effetto master nel modo Voice.")
for t in range(8):
    for s in range(4):
        add(f"{0x2200 + t * 4 + s:06X}",
            f"Which parameter of master effect type {t + 1} Control slider {s + 1} moves, when the sliders are set to the master effect.",
            f"Quale parametro dell'effetto master di tipo {t + 1} muove il cursore {s + 1}, quando i cursori sono sull'effetto master.")

# ---------------- Cambio di modo ----------------
add("0A0000", "Selects a master program on the instrument (Master mode).", "Sceglie un master sullo strumento (modo Master).")
add("0A0001", "Switches the instrument's mode (Voice, Performance, Multi, Master...).", "Cambia il modo dello strumento (Voice, Performance, Multi, Master...).")
add("0A0100", "The part shown for editing on the instrument.", "La parte mostrata per la modifica sullo strumento.")

# ---------------- Performance e Multi: comune ----------------
add("300060 360060",
    "Sends the A/D input part through the insertion effects A and B.",
    "Fa passare la parte d'ingresso A/D attraverso gli effetti insertion A e B.")
add("300300 360300",
    "Insertion effect A for the A/D input part.",
    "Effetto insertion A per la parte d'ingresso A/D.")
add("300400 360400",
    "Insertion effect B for the A/D input part.",
    "Effetto insertion B per la parte d'ingresso A/D.")
add("300064 360064",
    "Which part uses the insertion effect of the plug-in board: an internal part, the A/D part, a plug-in part, or off.",
    "Quale parte usa l'effetto insertion della scheda plug-in: una parte interna, la parte A/D, una parte plug-in, oppure nessuna.")
add("301003 361003",
    "Low band of the master EQ: shelving changes everything below the frequency, peaking only around it.",
    "Banda bassa dell'EQ master: shelving cambia tutto sotto la frequenza, peaking solo intorno.")
add("301013 361013",
    "High band of the master EQ: shelving changes everything above the frequency, peaking only around it.",
    "Banda alta dell'EQ master: shelving cambia tutto sopra la frequenza, peaking solo intorno.")
add("301100",
    "The master effect type: it processes the whole mix of the performance, after the other effects.",
    "Il tipo di effetto master: lavora sul mix completo della performance, dopo gli altri effetti.")
add("301122 361122",
    "Switches the master effect on or off for this program.",
    "Accende o spegne l'effetto master per questo programma.")
add("302040 362040 4C2040",
    "Identifies the plug-in board the data are meant for (not verified: no board to test).",
    "Identifica la scheda plug-in a cui sono destinati i dati (non verificato: nessuna scheda per provarlo).")
add("34xx00 38xx00",
    "How the audio input is used: stereo, left only, right only, or left and right mixed in mono.",
    "Come si usa l'ingresso audio: stereo, solo sinistro, solo destro, oppure sinistro e destro uniti in mono.")
add("34xx07 38xx07",
    "Which output jacks the audio input part goes to: main L&R or the assignable outputs.",
    "A quali uscite va la parte d'ingresso audio: L&R principali o le uscite assegnabili.")

# ---------------- Performance e Multi: parti ----------------
add("31xx01 37xx01",
    "Bank Select LSB of the voice played by the part (with the MSB it chooses the bank).",
    "Bank Select LSB della voce suonata dalla parte (con l'MSB sceglie il banco).")
add("31xx02 37xx02",
    "Number of the voice played by the part, within its bank.",
    "Numero della voce suonata dalla parte, nel suo banco.")
add("31xx09 37xx09",
    "How far up the pitch bend wheel bends the part, in semitones.",
    "Di quanto la rotella del pitch bend alza l'intonazione della parte, in semitoni.")
add("31xx0B 37xx0B",
    "How much the part's volume follows how hard you play: 0 always the same, higher values more dynamic.",
    "Quanto il volume della parte segue la forza con cui suoni: 0 sempre uguale, valori alti più dinamica.")
add("31xx0C 37xx0C",
    "Shifts the velocity response of the part: higher values make soft playing louder.",
    "Sposta la risposta alla dinamica della parte: valori alti rendono più forte il suonare piano.")
add("31xx16 37xx16",
    "Transposes the part in semitones.",
    "Traspone la parte di semitoni.")
add("31xx1A 37xx1A",
    "Portamento on or off for the part: the pitch glides from one note to the next.",
    "Portamento acceso o spento per la parte: l'intonazione scivola da una nota all'altra.")
add("31xx1B 37xx1B",
    "How long the portamento glide takes: higher values are slower.",
    "Quanto dura lo scivolamento del portamento: valori alti più lento.")
add("31xx1C 37xx1C",
    "Portamento mode: fingered glides only when notes overlap (legato), fulltime always.",
    "Modo del portamento: fingered scivola solo quando le note si sovrappongono (legato), fulltime sempre.")
add("31xx1E 37xx1E",
    "Which output jacks the part goes to: main L&R, a pair or a single assignable output; drum follows the drum kit's key settings.",
    "A quali uscite va la parte: L&R principali, una coppia o una singola uscita assegnabile; drum segue le impostazioni dei tasti del drum kit.")
add("31xx22 37xx22",
    "Offset to the sustain level of the voice's amplitude EG.",
    "Correzione del livello di sostegno dell'inviluppo di ampiezza della voce.")
add("31xx23 37xx23",
    "Offset to the attack time of the voice's amplitude EG: positive gives a slower start.",
    "Correzione del tempo di attacco dell'inviluppo di ampiezza della voce: positivo dà un inizio più lento.")
add("31xx25 37xx25",
    "Offset to the decay time of the voice's amplitude EG.",
    "Correzione del tempo di decadimento dell'inviluppo di ampiezza della voce.")
add("31xx26 37xx26",
    "Offset to the release time of the voice's amplitude EG: positive lets the sound ring longer.",
    "Correzione del tempo di rilascio dell'inviluppo di ampiezza della voce: positivo fa durare di più il suono.")
add("31xx27 37xx27",
    "Offset to the sustain level of the voice's filter EG.",
    "Correzione del livello di sostegno dell'inviluppo del filtro della voce.")
add("31xx28 37xx28",
    "Offset to the attack time of the voice's filter EG.",
    "Correzione del tempo di attacco dell'inviluppo del filtro della voce.")
add("31xx2A 37xx2A",
    "Offset to the decay time of the voice's filter EG.",
    "Correzione del tempo di decadimento dell'inviluppo del filtro della voce.")
add("31xx2B 37xx2B",
    "Offset to the release time of the voice's filter EG.",
    "Correzione del tempo di rilascio dell'inviluppo del filtro della voce.")
add("37xx24",
    "On keeps the pan set in the voice; off uses the part's own pan.",
    "On mantiene il pan impostato nella voce; off usa il pan della parte.")

# ---------------- Master ----------------
add("32xx01", "Transposes the zone by octaves.", "Traspone la zona di ottave.")
add("32xx02", "Transposes the zone in semitones.", "Traspone la zona di semitoni.")
add("32xx0A",
    "Bank Select LSB the zone sends to the external instrument.",
    "Bank Select LSB che la zona invia allo strumento esterno.")
add("32xx0B",
    "Program number the zone sends to the external instrument.",
    "Numero di programma che la zona invia allo strumento esterno.")
add("32xx0E",
    "The Control Change number sent by the zone's Control slider when the sliders are set to Zone.",
    "Il numero di Control Change inviato dal cursore della zona quando i cursori sono su Zone.")
add("32xx0F",
    "A further zone controller setting; the S90 ES Data List marks this address as reserved (to verify).",
    "Un'ulteriore impostazione dei controller della zona; la Data List dell'S90 ES indica questo indirizzo come riservato (da verificare).")
add("33000D",
    "The kind of program the master recalls: a voice, a performance or a multi.",
    "Il tipo di programma che il master richiama: una voce, una performance o un multi.")
add("33000E",
    "Bank Select MSB of the voice or performance the master recalls.",
    "Bank Select MSB della voce o performance che il master richiama.")
add("33000F",
    "Bank Select LSB of the voice or performance the master recalls.",
    "Bank Select LSB della voce o performance che il master richiama.")
add("330010",
    "Number of the program the master recalls.",
    "Numero del programma che il master richiama.")
add("330011",
    "On: the keyboard is split or layered into the four zones, each with its own channel and range, to play internal and external instruments.",
    "On: la tastiera è divisa o sovrapposta nelle quattro zone, ognuna con il suo canale e la sua estensione, per suonare strumenti interni ed esterni.")

# ---------------- Voice: LFO comune ----------------
add("400600", "The point of the wave where the common LFO starts when it is reset by a key.", "Il punto dell'onda da cui riparte l'LFO comune quando un tasto lo azzera.")
add("400603", "With tempo sync on, the note value of one LFO cycle, following the arpeggio or sequence tempo.", "Con la sincronizzazione al tempo, il valore di nota di un ciclo dell'LFO, che segue il tempo dell'arpeggio o della sequenza.")
add("400607", "How long the LFO stays at its full depth before fading out.", "Quanto l'LFO resta alla massima profondità prima di sfumare.")
add("400608", "How long the LFO takes to fade out after the hold time.", "Quanto impiega l'LFO a sfumare dopo il tempo di hold.")
for box, (d_id, depth_id) in enumerate([("40060A", "40060B"), ("40060D", "40060E"), ("400610", "400611")], 1):
    add(d_id, f"What LFO box {box} modulates: amplitude (tremolo), pitch (vibrato), filter (wah), resonance, pan or the element LFO speed.",
        f"Cosa modula il riquadro LFO {box}: ampiezza (tremolo), intonazione (vibrato), filtro (wah), risonanza, pan o velocità dell'LFO dell'elemento.")
    add(depth_id, f"How much LFO box {box} modulates its destination.", f"Quanto il riquadro LFO {box} modula la sua destinazione.")
add("400613", "How many steps the user LFO wave has (2 to 16).", "Quanti passi ha l'onda LFO utente (da 2 a 16).")
add("400614", "How the user wave moves between steps: off jumps, up, down or up&down slide.", "Come si muove l'onda utente tra un passo e l'altro: off salta, up, down o up&down scivolano.")
add(" ".join(f"{0x400615 + i:06X}" for i in range(16)),
    "Value of this step of the user LFO wave (0–127).",
    "Valore di questo passo dell'onda LFO utente (0–127).")
add("400625", "How much the LFO speed changes at random; 0 keeps it steady.", "Quanto cambia a caso la velocità dell'LFO; 0 la tiene fissa.")

# ---------------- Voice: elementi ----------------
add("41xx00", "Switches the element on or off.", "Accende o spegne l'elemento.")
add("41xx0B", "How the key position moves the element's pan around C3: positive moves low notes left and high notes right.", "Quanto la posizione del tasto sposta il pan dell'elemento intorno a C3: positivo porta le note gravi a sinistra e le acute a destra.")
add("41xx12", "Synchronises the element's key-on delay to the arpeggio or sequence tempo.", "Sincronizza il ritardo d'attacco dell'elemento al tempo dell'arpeggio o della sequenza.")
add("41xx1C", "With tempo sync on, the note value of the element's key-on delay.", "Con la sincronizzazione al tempo, il valore di nota del ritardo d'attacco dell'elemento.")
add("41xx13", "Level of the element sent to the reverb.", "Livello dell'elemento inviato al riverbero.")
add("41xx14", "Level of the element sent to the chorus.", "Livello dell'elemento inviato al chorus.")
add("41xx16", "Which insertion effect processes the element: A, B, or thru to bypass both.", "Quale effetto insertion elabora l'elemento: A, B, oppure thru per saltarli entrambi.")
add("42xx01", "Fine tuning of the element.", "Accordatura fine dell'elemento.")
add("42xx02", "How much velocity changes the element's pitch: positive raises it the harder you play.", "Quanto la dinamica cambia l'intonazione dell'elemento: positivo la alza più forte suoni.")
add("42xx1D", "How the key position affects the fine tuning around C3: positive makes low notes flatter and high notes sharper (stretched tuning).", "Quanto la posizione del tasto influisce sull'accordatura fine intorno a C3: positivo abbassa le note gravi e alza le acute (accordatura allargata).")
add("43xx00", "The filter type: low pass, high pass, band pass, band eliminate and their combinations; it shapes the tone of the element.", "Il tipo di filtro: passa basso, passa alto, passa banda, elimina banda e le loro combinazioni; dà forma al timbro dell'elemento.")
add("43xx06", "How much velocity changes the resonance: positive gives more resonance the harder you play.", "Quanto la dinamica cambia la risonanza: positivo dà più risonanza più forte suoni.")
add("43xx07", "Cutoff of the extra high pass filter (with the LPF12 and LPF6 types).", "Frequenza di taglio del filtro passa alto aggiuntivo (con i tipi LPF12 e LPF6).")
add("43xx0A", "Distance between the two cutoff frequencies of the dual filter types and LPF12+BPF6.", "Distanza tra le due frequenze di taglio dei filtri doppi e di LPF12+BPF6.")
add("43xx0C", "Gain of the signal going into the filter: higher values drive it harder.", "Guadagno del segnale che entra nel filtro: valori alti lo spingono di più.")
add("44xx00", "The element's EQ: low/high shelving, parametric, a fixed boost of 6, 12 or 18 dB, or thru.", "L'EQ dell'elemento: low/high a scaffale, parametrico, un aumento fisso di 6, 12 o 18 dB, oppure thru.")
add("44xx41", "Restarts the element LFO with each key you play.", "Fa ripartire l'LFO dell'elemento a ogni tasto suonato.")
add("44xx42", "How long after the key is pressed the element LFO starts.", "Dopo quanto tempo dalla pressione del tasto parte l'LFO dell'elemento.")
add("44xx44", "Depth of the element LFO on the volume (tremolo).", "Profondità dell'LFO dell'elemento sul volume (tremolo).")
add("44xx45", "Depth of the element LFO on the pitch (vibrato).", "Profondità dell'LFO dell'elemento sull'intonazione (vibrato).")
add("44xx46", "Depth of the element LFO on the filter cutoff (wah).", "Profondità dell'LFO dell'elemento sul filtro (wah).")
add("44xx50", "Phase offset of the common LFO for this element: elements can move out of step with each other.", "Spostamento di fase dell'LFO comune per questo elemento: gli elementi possono muoversi sfasati tra loro.")
for b in (1, 2, 3):
    add(f"44xx{0x50 + b:02X}", f"How much of the LFO box {b} depth reaches this element.", f"Quanto della profondità del riquadro LFO {b} arriva a questo elemento.")

# ---------------- Drum kit: tasti ----------------
add("47xx00", "Switches the drum key on or off.", "Accende o spegne il tasto della batteria.")
add("47xx01", "What the key plays: a preset wave or a voice.", "Cosa suona il tasto: una wave di fabbrica o una voce.")
add("47xx03", "Whether the key reacts to note-off; off lets a hit ring out naturally even if the key is released.", "Se il tasto reagisce al rilascio della nota; off lascia suonare il colpo fino in fondo anche se si lascia il tasto.")
add("47xx05", "Keys in the same alternate group cut each other off, like open and closed hi-hat.", "I tasti dello stesso gruppo alternato si interrompono a vicenda, come hi-hat aperto e chiuso.")
add("47xx08", "Bank of the voice played by the key, when the key plays a voice.", "Banco della voce suonata dal tasto, quando il tasto suona una voce.")
add("47xx0C", "How much the key's sound jumps to a random pan position at each hit.", "Quanto il suono del tasto si sposta a caso nel pan a ogni colpo.")
add("47xx0E", "Level of the key sent to the reverb.", "Livello del tasto inviato al riverbero.")
add("47xx0F", "Level of the key sent to the chorus.", "Livello del tasto inviato al chorus.")
add("47xx11", "Which insertion effect processes the key: A, B, or thru to bypass both.", "Quale effetto insertion elabora il tasto: A, B, oppure thru per saltarli entrambi.")
add("47xx12", "Which output the key goes to: main L&R or an assignable output (to treat it separately on a mixer).", "A quale uscita va il tasto: L&R principali o un'uscita assegnabile (per trattarlo a parte sul mixer).")
add("47xx20", "Volume of the drum key.", "Volume del tasto della batteria.")
add("47xx21", "How much the key's volume follows how hard you play.", "Quanto il volume del tasto segue la forza con cui suoni.")
add("47xx24", "Decay 1 time of the key's amplitude envelope: how fast the hit drops after the attack.", "Tempo di decadimento 1 dell'inviluppo del tasto: quanto in fretta scende il colpo dopo l'attacco.")
add("48xx02", "How much velocity changes the key's pitch: positive raises it the harder you hit.", "Quanto la dinamica cambia l'intonazione del tasto: positivo la alza più forte colpisci.")
add("49xx06", "Cutoff of the key's high pass filter: higher values remove more low end.", "Frequenza di taglio del filtro passa alto del tasto: valori alti tolgono più bassi.")
add("4Axx00", "The key's EQ: low/high shelving, parametric, a fixed boost of 6, 12 or 18 dB, or thru.", "L'EQ del tasto: low/high a scaffale, parametrico, un aumento fisso di 6, 12 o 18 dB, oppure thru.")

# ---------------- Voce plug-in (non verificato) ----------------
PLG = [
    ("4C0002", "What happens when the same note is played twice: single stops the previous one, multi lets both ring.", "Cosa succede se si suona due volte la stessa nota: single interrompe la precedente, multi le lascia suonare entrambe."),
    ("4C0003", "Mono plays one note at a time, poly plays chords.", "Mono suona una nota alla volta, poly suona gli accordi."),
    ("4C0005", "Pitch bend range, in semitones.", "Estensione del pitch bend, in semitoni."),
    ("4C0008", "Portamento on or off: the pitch glides from one note to the next.", "Portamento acceso o spento: l'intonazione scivola da una nota all'altra."),
    ("4C0009", "How long the portamento glide takes.", "Quanto dura lo scivolamento del portamento."),
    ("4C000A", "How insertion effects A and B are connected: parallel, A into B, or B into A.", "Come sono collegati gli effetti insertion A e B: in parallelo, A verso B o B verso A."),
    ("4C0100", "The reverb type.", "Il tipo di riverbero."),
    ("4C0122", "Level of the reverb return in the mix.", "Livello del ritorno del riverbero nel mix."),
    ("4C0123", "Pan of the reverb return.", "Pan del ritorno del riverbero."),
    ("4C0200", "The chorus type.", "Il tipo di chorus."),
    ("4C0222", "Level of the chorus return in the mix.", "Livello del ritorno del chorus nel mix."),
    ("4C0223", "Pan of the chorus return.", "Pan del ritorno del chorus."),
    ("4C0224", "How much of the chorus is sent on to the reverb.", "Quanto del chorus viene mandato al riverbero."),
    ("4C0300", "Type of insertion effect A.", "Tipo dell'effetto insertion A."),
    ("4C0400", "Type of insertion effect B.", "Tipo dell'effetto insertion B."),
    ("4C0500 4C0505", "The controller used by this controller set.", "Il controller usato da questo set di controller."),
    ("4C0501 4C0506", "The parameter the controller set changes.", "Il parametro che il set di controller cambia."),
    ("4C0503 4C0508", "How much the controller changes its destination; negative reverses it.", "Quanto il controller cambia la sua destinazione; negativo la inverte."),
    ("4C1000", "Bank Select MSB of the plug-in board voice used.", "Bank Select MSB della voce della scheda plug-in usata."),
    ("4C1001", "Bank Select LSB of the plug-in board voice used.", "Bank Select LSB della voce della scheda plug-in usata."),
    ("4C1002", "Number of the plug-in board voice used.", "Numero della voce della scheda plug-in usata."),
    ("4C1004", "How much the volume follows how hard you play.", "Quanto il volume segue la forza con cui suoni."),
    ("4C1005", "Shifts the velocity response: higher values make soft playing louder.", "Sposta la risposta alla dinamica: valori alti rendono più forte il suonare piano."),
    ("4C1007", "Vibrato depth of the LFO on the pitch.", "Profondità del vibrato dell'LFO sull'intonazione."),
    ("4C1008", "How long after the key is pressed the vibrato starts.", "Dopo quanto tempo dalla pressione del tasto parte il vibrato."),
    ("4C1009", "How much the modulation wheel moves the filter cutoff.", "Quanto la rotella della modulazione sposta il filtro."),
    ("4C100B", "How much vibrato the modulation wheel adds.", "Quanto vibrato aggiunge la rotella della modulazione."),
    ("4C100C", "How much filter modulation (wah) the modulation wheel adds.", "Quanta modulazione del filtro (wah) aggiunge la rotella della modulazione."),
    ("4C100D", "How much tremolo the modulation wheel adds.", "Quanto tremolo aggiunge la rotella della modulazione."),
    ("4C100E", "How much aftertouch bends the pitch.", "Quanto l'aftertouch piega l'intonazione."),
    ("4C100F", "How much aftertouch moves the filter cutoff.", "Quanto l'aftertouch sposta il filtro."),
    ("4C1011", "How much vibrato aftertouch adds.", "Quanto vibrato aggiunge l'aftertouch."),
    ("4C1012", "How much filter modulation (wah) aftertouch adds.", "Quanta modulazione del filtro (wah) aggiunge l'aftertouch."),
    ("4C1013", "How much tremolo aftertouch adds.", "Quanto tremolo aggiunge l'aftertouch."),
    ("4C1014", "The Control Change number used as assignable controller 1 (AC1).", "Il numero di Control Change usato come controller assegnabile 1 (AC1)."),
    ("4C1015", "How much AC1 moves the filter cutoff.", "Quanto AC1 sposta il filtro."),
    ("4C1017", "How much vibrato AC1 adds.", "Quanto vibrato aggiunge AC1."),
    ("4C1018", "How much filter modulation (wah) AC1 adds.", "Quanta modulazione del filtro (wah) aggiunge AC1."),
    ("4C1019", "How much tremolo AC1 adds.", "Quanto tremolo aggiunge AC1."),
    ("4C101A", "Pitch at the moment the key is pressed, relative to the normal pitch.", "Intonazione nel momento in cui si preme il tasto, rispetto a quella normale."),
    ("4C101B", "How long the pitch takes to reach the normal pitch.", "Quanto impiega l'intonazione a raggiungere quella normale."),
    ("4C101C", "Pitch reached after the key is released.", "Intonazione raggiunta dopo aver lasciato il tasto."),
    ("4C101D", "How long the pitch takes to move after the key is released.", "Quanto impiega l'intonazione a spostarsi dopo aver lasciato il tasto."),
    ("4C101E", "Boost or cut of the low band.", "Aumento o taglio della banda bassa."),
    ("4C101F", "Boost or cut of the high band.", "Aumento o taglio della banda alta."),
    ("4C1020", "Frequency of the low band.", "Frequenza della banda bassa."),
    ("4C1021", "Frequency of the high band.", "Frequenza della banda alta."),
    ("4C1022", "Cutoff of the high pass filter: higher values remove more low end.", "Frequenza del filtro passa alto: valori alti tolgono più bassi."),
    ("4C700C", "Main category of the plug-in voice, as used by Category Search.", "Categoria principale della voce plug-in, come la usa Category Search."),
    ("4C7041", "Offset to the low band of the master EQ.", "Correzione della banda bassa dell'EQ master."),
    ("4C7042", "Offset to the low-mid band of the master EQ.", "Correzione della banda medio-bassa dell'EQ master."),
    ("4C7043", "Offset to the high-mid band of the master EQ.", "Correzione della banda medio-alta dell'EQ master."),
    ("4C7044", "Offset to the high band of the master EQ.", "Correzione della banda alta dell'EQ master."),
]
for ids, en, it in PLG:
    add(ids, en + " Plug-in voice: from the documentation, not verified.", it + " Voce plug-in: dalla documentazione, non verificato.")

# ---------------- Byte di bit: un interruttore per bit (prove del 4/12/2026) ----------------
add("31xx1F.0",
    "The part plays from the keyboard (Layer). Off: the part is silent from the keyboard but still receives MIDI on its channel.",
    "La parte suona dalla tastiera (Layer). Spento: la parte non suona dalla tastiera, ma riceve ancora il MIDI sul suo canale.")
add("31xx1F.1 37xx1F.1",
    "The arpeggio plays this part.",
    "L'arpeggio suona questa parte.")
add("31xx1F.2 37xx1F.2",
    "The part receives Control Change messages (wheels, sliders, pedals assigned to a CC).",
    "La parte riceve i Control Change (rotelle, cursori, pedali assegnati a un CC).")
add("31xx1F.5 37xx1F.5",
    "The part receives aftertouch (key pressure).",
    "La parte riceve l'aftertouch (pressione sui tasti).")
add("31xx1F.6 37xx1F.6",
    "The part receives pitch bend.",
    "La parte riceve il pitch bend.")
add("31xx20.0 37xx20.0",
    "The part receives expression (CC 11).",
    "La parte riceve l'expression (CC 11).")
add("31xx20.3 37xx20.3",
    "The part receives sustain and sostenuto pedals.",
    "La parte riceve i pedali sustain e sostenuto.")
add("31xx20.5 37xx20.5",
    "The part receives the modulation wheel.",
    "La parte riceve la rotella della modulazione.")
add("31xx21.1 37xx21.1",
    "The part receives the assignable footswitch.",
    "La parte riceve l'interruttore a pedale assegnabile.")
add("31xx21.2 37xx21.2",
    "The part receives foot controller 1.",
    "La parte riceve il foot controller 1.")
add("31xx21.0 37xx21.0",
    "The part receives foot controller 2.",
    "La parte riceve il foot controller 2.")
add("31xx21.3 37xx21.3",
    "The part receives the breath controller.",
    "La parte riceve il breath controller.")
add("31xx21.4 37xx21.4",
    "The part receives the ASSIGN 1 slider.",
    "La parte riceve il cursore ASSIGN 1.")
add("31xx21.5 37xx21.5",
    "The part receives the ASSIGN 2 slider.",
    "La parte riceve il cursore ASSIGN 2.")
add("31xx21.6 37xx21.6",
    "The part receives the ribbon controller.",
    "La parte riceve il ribbon controller.")
add("32xx00.0",
    "The MIDI channel the zone sends on: the internal part on that channel, or the external instrument set to it.",
    "Il canale MIDI su cui trasmette la zona: la parte interna su quel canale, o lo strumento esterno impostato su di esso.")
add("32xx00.4",
    "The zone plays external instruments through MIDI OUT.",
    "La zona suona strumenti esterni attraverso il MIDI OUT.")
add("32xx00.5",
    "The zone plays the internal tone generator.",
    "La zona suona il generatore interno.")
add("32xx05.0",
    "When the master is selected, the zone sends Bank Select to the internal tone generator.",
    "Quando si sceglie il master, la zona invia il Bank Select al generatore interno.")
add("32xx05.1",
    "When the master is selected, the zone sends Program Change to the internal tone generator.",
    "Quando si sceglie il master, la zona invia il Program Change al generatore interno.")
add("32xx05.2",
    "Third bit of the zone's transmit switches for the tone generator, usually read as ribbon (the Data List describes only Bank Select and Program Change).",
    "Terzo bit degli interruttori di trasmissione della zona verso il generatore, di solito letto come ribbon (la Data List descrive solo Bank Select e Program Change).")
add("32xx0C.3",
    "When the master is selected, the zone sends Bank Select to the external instrument.",
    "Quando si sceglie il master, la zona invia il Bank Select allo strumento esterno.")
add("32xx0C.4",
    "When the master is selected, the zone sends Program Change to the external instrument.",
    "Quando si sceglie il master, la zona invia il Program Change allo strumento esterno.")
add("32xx0C.0",
    "The zone sends volume and expression.",
    "La zona invia volume ed expression.")
add("32xx0C.1",
    "The zone sends pan.",
    "La zona invia il pan.")
add("32xx0C.2",
    "The zone sends the sustain pedal.",
    "La zona invia il pedale sustain.")
add("32xx0C.5",
    "The zone sends aftertouch.",
    "La zona invia l'aftertouch.")
add("32xx0C.6",
    "The zone sends pitch bend.",
    "La zona invia il pitch bend.")
add("32xx0D.0",
    "The zone sends foot controller 2.",
    "La zona invia il foot controller 2.")
add("32xx0D.1",
    "The zone sends the assignable footswitch.",
    "La zona invia l'interruttore a pedale assegnabile.")
add("32xx0D.2",
    "The zone sends foot controller 1.",
    "La zona invia il foot controller 1.")
add("32xx0D.3",
    "The zone sends the breath controller.",
    "La zona invia il breath controller.")
add("32xx0D.4",
    "The zone sends the modulation wheel.",
    "La zona invia la rotella della modulazione.")
add("32xx0D.5",
    "The zone sends the zone's control slider.",
    "La zona invia il cursore della zona.")
add("32xx0D.6",
    "The zone sends the assign knob.",
    "La zona invia la manopola assegnabile.")
add("41xx18.0",
    "Controller Set 1 affects this element.",
    "Il Controller Set 1 agisce su questo elemento.")
add("41xx18.1",
    "Controller Set 2 affects this element.",
    "Il Controller Set 2 agisce su questo elemento.")
add("41xx18.2",
    "Controller Set 3 affects this element.",
    "Il Controller Set 3 agisce su questo elemento.")
add("41xx18.3",
    "Controller Set 4 affects this element.",
    "Il Controller Set 4 agisce su questo elemento.")
add("41xx18.4",
    "Controller Set 5 affects this element.",
    "Il Controller Set 5 agisce su questo elemento.")
add("41xx18.5",
    "Controller Set 6 affects this element.",
    "Il Controller Set 6 agisce su questo elemento.")
add("41xx1A.0",
    "Box 1 of the common LFO affects this element.",
    "Il riquadro 1 dell'LFO comune agisce su questo elemento.")
add("41xx1A.1",
    "Box 2 of the common LFO affects this element.",
    "Il riquadro 2 dell'LFO comune agisce su questo elemento.")
add("41xx1A.2",
    "Box 3 of the common LFO affects this element.",
    "Il riquadro 3 dell'LFO comune agisce su questo elemento.")


def main():
    current = json.loads(dest.read_text(encoding="utf-8"))
    kept = [h for h in current if "ids" not in h]
    seen = {}
    for ids, en, it in E:
        for i in ids:
            if i in seen:
                raise SystemExit(f"indirizzo ripetuto: {i}")
            seen[i] = en
    out = [{"ids": ids, "en": en, "it": it} for ids, en, it in E] + kept
    dest.write_text(json.dumps(out, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(f"{dest.name}: {len(E)} voci per indirizzo ({len(seen)} indirizzi), {len(kept)} per nome")


if __name__ == "__main__":
    main()
