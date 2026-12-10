"""Descrizioni dei parametri per la striscia informativa dell'editor (revisione 3/12, bug 17).

Testi scritti per questo progetto a partire dai concetti del manuale S90 ES, non copiati.
Ogni voce: espressione sul nome, espressione facoltativa sulla sezione, testo inglese e italiano.
Vince la prima che corrisponde. Genera app/resources/param_help.json.
Uso: python3 tools/param_help.py
"""
import json
from pathlib import Path

H = [
    # ---- Key follow and scaling (before the generic velocity entries) ----
    (r"Level Sens", r"Key Follow", "How much the key position changes the volume: positive values make higher notes louder, around the centre key.",
     "Quanto la posizione del tasto cambia il volume: valori positivi rendono più forti le note acute, intorno al tasto centrale."),
    (r"Time Sens", r"Key Follow", "How much the key position changes the envelope times: positive values make higher notes faster, around the centre key.",
     "Quanto la posizione del tasto cambia i tempi dell'inviluppo: valori positivi rendono più veloci le note acute, intorno al tasto centrale."),
    (r"Cutoff Sens|Key Follow", r"Filter.*Key Follow", "How much the key position moves the cutoff: positive values open the filter on higher notes.",
     "Quanto la posizione del tasto sposta il taglio: valori positivi aprono il filtro sulle note acute."),
    (r"Center Key", None, "Key around which key follow acts: notes above and below it are changed in opposite directions.",
     "Tasto intorno a cui agisce il key follow: le note sopra e sotto cambiano in direzioni opposte."),
    (r"^Note$", r"Scaling", "Key of this scaling point. The four points draw a curve of offsets across the keyboard.",
     "Tasto di questo punto di scala. I quattro punti disegnano una curva di variazioni lungo la tastiera."),
    (r"^Offset$", r"Scaling", "Change applied at this scaling point, added to the normal value.", "Variazione applicata in questo punto di scala, aggiunta al valore normale."),
    (r"Velocity Curve", None, "Shape of the response to key velocity: from soft to hard, and fixed curves.", "Forma della risposta alla dinamica del tocco: da morbida a dura, e curve fisse."),
    (r"Half Damper", None, "The element reacts to a half-pressed sustain pedal (needs a pedal that supports it).",
     "L'element reagisce al pedale di sustain premuto a metà (serve un pedale che lo supporti)."),
    (r"Time Dest", None, "Which envelope stages are changed by the velocity time sensitivity.", "Quali fasi dell'inviluppo cambiano con la sensibilità dei tempi alla dinamica."),
    # ---- Envelope generators (sections …:AEG/FEG/PEG) ----
    (r"Time$", r"EG:(Attack|Init)|AEG:Attack|FEG:Attack|PEG:Attack",
     "How long the envelope takes to go from the start level to its attack level after a key is pressed. Higher values give a slower, softer start.",
     "Quanto impiega l'inviluppo a passare dal livello iniziale al livello di attacco dopo la pressione del tasto. Valori alti danno un inizio più lento e morbido."),
    (r"Time$", r"Decay 1", "Time of the first decay stage, from the attack level to the Decay 1 level.",
     "Durata del primo decadimento, dal livello di attacco al livello Decay 1."),
    (r"Time$", r"Decay 2", "Time of the second decay stage, towards the sustain level held while the key stays down.",
     "Durata del secondo decadimento, verso il livello di sostegno mantenuto finché il tasto resta premuto."),
    (r"Time$", r"Release", "How long the sound takes to fade after the key is released.",
     "Quanto impiega il suono a spegnersi dopo il rilascio del tasto."),
    (r"Time$", r"Hold", "Time the envelope holds its initial level before the attack begins.",
     "Tempo per cui l'inviluppo resta al livello iniziale prima che cominci l'attacco."),
    (r"Time$", r"Sustain", "How long the sustain level is held: 127 holds it while the key is down; lower values let it fall even with the key held.",
     "Per quanto si mantiene il livello di sostegno: 127 lo tiene finché il tasto è premuto; valori più bassi lo lasciano calare anche con il tasto premuto."),
    (r"Level$", r"EG:(Init|Attack|Decay|Release|Hold|Sustain)|AEG|FEG|PEG",
     "Level reached at the end of this stage of the envelope. For pitch and filter it is relative to the normal value (negative = below).",
     "Livello raggiunto alla fine di questa fase dell'inviluppo. Per altezza e filtro è relativo al valore normale (negativo = sotto)."),
    (r"Time Sens", None, "How much the key velocity changes the envelope times: positive values make harder playing faster.",
     "Quanto la dinamica del tocco cambia i tempi dell'inviluppo: valori positivi rendono più veloce un tocco più forte."),
    (r"Depth$", r"FEG|Filter:FEG", "Amount of the filter envelope applied to the cutoff: positive opens the filter, negative closes it.",
     "Quantità dell'inviluppo del filtro applicata al taglio: positivo apre il filtro, negativo lo chiude."),
    (r"Depth$", r"PEG|Pitch", "Amount of the pitch envelope: how far the pitch moves following the envelope.",
     "Quantità dell'inviluppo di altezza: di quanto si sposta l'intonazione seguendo l'inviluppo."),
    # ---- Filter ----
    (r"^(Cutoff|Cutoff Frequency)$", None, "Cutoff frequency of the filter: frequencies beyond it are reduced. Lower values make the sound darker.",
     "Frequenza di taglio del filtro: le frequenze oltre questo punto si attenuano. Valori bassi rendono il suono più scuro."),
    (r"^(Reso|Resonance)$", None, "Emphasis around the cutoff frequency. High values give a more pronounced, whistling peak.",
     "Enfasi intorno alla frequenza di taglio. Valori alti danno un picco più marcato, quasi un fischio."),
    (r"^Type$", r"Filter", "Kind of filter: low pass (LPF), high pass (HPF), band pass (BPF), band eliminate (BEF) and their slopes. «thru» leaves the sound unfiltered.",
     "Tipo di filtro: passa basso (LPF), passa alto (HPF), passa banda (BPF), elimina banda (BEF) e le loro pendenze. «thru» lascia il suono senza filtro."),
    (r"FEG Depth", None, "How much the filter envelope moves the cutoff.", "Quanto l'inviluppo del filtro sposta la frequenza di taglio."),
    (r"Cutoff Sens|Velo Sens", r"Filter", "How much key velocity changes the cutoff: positive opens the filter when playing harder.",
     "Quanto la dinamica cambia il taglio: positivo apre il filtro suonando più forte."),
    # ---- Amp / main ----
    (r"^Volume$", None, "Output level. 100 is the usual level; 127 is the maximum.", "Livello d'uscita. 100 è il livello abituale; 127 il massimo."),
    (r"^(Pan|Voice Pan|Alt Pan)$", None, "Position in the stereo image: L63 full left, C centre, R63 full right. «Alt Pan» alternates the position at every note.",
     "Posizione nel panorama stereo: L63 tutto a sinistra, C al centro, R63 tutto a destra. «Alt Pan» alterna la posizione a ogni nota."),
    (r"^Random$", r"Pan|Amp|Elem", "Random variation of the pan position at every note.", "Variazione casuale della posizione stereo a ogni nota."),
    (r"Level Sens", None, "How much key velocity changes the volume: positive values make soft playing quieter.",
     "Quanto la dinamica cambia il volume: valori positivi rendono più piano il tocco leggero."),
    (r"^(Reverb|Reverb Send)$", None, "Amount of this sound sent to the Reverb effect.", "Quantità di questo suono mandata all'effetto Reverb."),
    (r"^(Chorus|Chorus Send)$", None, "Amount of this sound sent to the Chorus effect.", "Quantità di questo suono mandata all'effetto Chorus."),
    (r"^Return$", r"Reverb", "Level of the Reverb effect coming back into the mix.", "Livello dell'effetto Reverb che torna nel mix."),
    (r"^Return$", r"Chorus", "Level of the Chorus effect coming back into the mix.", "Livello dell'effetto Chorus che torna nel mix."),
    (r"Send To Reverb", None, "Part of the Chorus output sent on to the Reverb: 0 keeps the two effects separate.",
     "Parte dell'uscita del Chorus mandata al Reverb: 0 tiene separati i due effetti."),
    (r"^Dry Level$", None, "Level of the sound without effects.", "Livello del suono senza effetti."),
    # ---- Pitch ----
    (r"^(Coarse|Note Shift)$", None, "Transposition in semitones.", "Trasposizione in semitoni."),
    (r"^(Fine|Detune)$", None, "Fine tuning, in small steps of a semitone.", "Intonazione fine, a piccoli passi di semitono."),
    (r"^PB (Upper|Lower)$", None, "Range of the pitch bend wheel upward or downward, in semitones.", "Escursione della rotella pitch bend verso l'alto o verso il basso, in semitoni."),
    (r"^Microtuning$", None, "Tuning system of the scale: equal temperament or historical and ethnic tunings.",
     "Sistema di accordatura della scala: temperamento equabile o accordature storiche ed etniche."),
    (r"M\.tuning Root", None, "Key note the chosen tuning system is built on.", "Nota di riferimento su cui si costruisce l'accordatura scelta."),
    # ---- Modes / portamento ----
    (r"^(Polyphony|Mono/Poly)$", None, "Poly plays several notes at once; mono plays one at a time (useful for leads and basses).",
     "Poly suona più note insieme; mono una alla volta (utile per assoli e bassi)."),
    (r"Key On Assign", None, "With «single» a repeated note cuts the previous one; with «multi» they overlap.",
     "Con «single» una nota ripetuta interrompe la precedente; con «multi» si sovrappongono."),
    (r"^(Switch|Portamento)$", r"Portamento", "Turns portamento on: the pitch glides from one note to the next.",
     "Attiva il portamento: l'intonazione scivola da una nota alla successiva."),
    (r"^(Time|PortaTime)$", r"Portamento", "Duration of the portamento glide.", "Durata della scivolata del portamento."),
    (r"^(Mode|PortaMode)$", r"Portamento", "«fingered» glides only when notes are played legato; «fulltime» always.",
     "«fingered» scivola solo suonando legato; «fulltime» sempre."),
    (r"Time Mode", None, "«rate»: constant speed, so wider intervals take longer; «time»: constant duration whatever the interval.",
     "«rate»: velocità costante, gli intervalli ampi durano di più; «time»: durata costante qualunque sia l'intervallo."),
    (r"Legato Slope", None, "How the attack of notes played legato is softened in mono mode.", "Quanto si ammorbidisce l'attacco delle note legate in modo mono."),
    # ---- Ranges ----
    (r"Key Range|Note Limit", None, "Lowest and highest key that play this element or part.", "Tasto più basso e più alto che suonano questo element o questa parte."),
    (r"Velocity Range|Velocity Limit", None, "Lowest and highest velocity that play this element or part: useful for layers that change with touch.",
     "Dinamica minima e massima che suonano questo element o questa parte: utile per strati che cambiano con il tocco."),
    # ---- Elements / wave ----
    (r"^Wave$", None, "Waveform (sample) played by the element. Choose it by category in the selection window.",
     "Forma d'onda (campione) suonata dall'element. Si sceglie per categoria nella finestra di scelta."),
    (r"Element Switch|^Switch$", r"Elem", "Turns the element on or off.", "Accende o spegne l'element."),
    (r"VelCrossFade", None, "Softens the edges of the velocity range: the element fades in and out instead of switching.",
     "Ammorbidisce i bordi dell'intervallo di dinamica: l'element sfuma invece di accendersi di colpo."),
    (r"KeyOnDelay", None, "Delay between the key press and the start of the element.", "Ritardo tra la pressione del tasto e l'inizio dell'element."),
    # ---- LFO ----
    (r"LFO Wave|^Wave$", r"LFO", "Shape of the low frequency oscillator that modulates pitch, filter or volume.",
     "Forma dell'oscillatore a bassa frequenza che modula altezza, filtro o volume."),
    (r"LFO Speed|^Speed$", None, "Speed of the LFO modulation.", "Velocità della modulazione dell'LFO."),
    (r"Tempo Sync", None, "Locks the LFO speed to the tempo of the arpeggiator or sequencer.", "Lega la velocità dell'LFO al tempo dell'arpeggiatore o del sequencer."),
    (r"Delay Time", r"LFO", "Time before the LFO starts after a key is pressed.", "Tempo prima che l'LFO cominci dopo la pressione del tasto."),
    (r"Fade In Time", None, "Time the LFO takes to reach full depth.", "Tempo che l'LFO impiega a raggiungere la profondità piena."),
    (r"Key On Reset", None, "Restarts the LFO cycle at every new note.", "Fa ripartire il ciclo dell'LFO a ogni nuova nota."),
    # ---- Arpeggiator ----
    (r"ARP Switch", None, "Turns the arpeggiator on.", "Accende l'arpeggiatore."),
    (r"Main Type|ARP[1-5]$|ARPType", None, "Arpeggio pattern, chosen by category. ARP1–5 are the five patterns recalled by the panel buttons.",
     "Figura dell'arpeggio, scelta per categoria. ARP1–5 sono le cinque figure richiamate dai pulsanti del pannello."),
    (r"^Hold$", r"Arp", "The arpeggio keeps playing after the keys are released.", "L'arpeggio continua anche dopo il rilascio dei tasti."),
    (r"Unit Multiply", None, "Stretches or shortens the arpeggio timing (200% = half speed, 50% = double speed).",
     "Allunga o accorcia i tempi dell'arpeggio (200% = metà velocità, 50% = doppia)."),
    (r"Swing", None, "Delays the off-beat notes for a swing feel.", "Ritarda le note in levare per un andamento swing."),
    (r"Gate Time Rate", None, "Length of the arpeggio notes compared with the pattern.", "Durata delle note dell'arpeggio rispetto alla figura."),
    (r"Velocity Rate", None, "Velocity of the arpeggio notes compared with the pattern.", "Dinamica delle note dell'arpeggio rispetto alla figura."),
    (r"^Key Mode$", None, "How the arpeggio follows the keys: in the order played, sorted, or directly.", "Come l'arpeggio segue i tasti: nell'ordine suonato, ordinato o diretto."),
    (r"^Velocity Mode$", None, "Whether the arpeggio uses the velocity of the pattern or of the keys played.", "Se l'arpeggio usa la dinamica della figura o quella dei tasti suonati."),
    (r"^Tempo$|ARP Tempo", None, "Tempo of the arpeggiator in beats per minute.", "Tempo dell'arpeggiatore in battiti al minuto."),
    # ---- Controllers ----
    (r"^Source$", r"Controllers", "Physical controller that drives this assignment (wheel, aftertouch, knobs, foot controller…).",
     "Controller fisico che comanda questa assegnazione (rotella, aftertouch, manopole, pedale…)."),
    (r"^Destination$", r"Controllers", "Parameter changed by the controller.", "Parametro modificato dal controller."),
    (r"^Depth$", r"Controllers", "How much the controller changes the destination; negative values work the other way round.",
     "Quanto il controller cambia la destinazione; valori negativi agiscono al contrario."),
    (r"^(AssignA|AssignB|Assign1|Assign2)$", None, "Value of the assignable knob: it changes the parameter chosen in the controller settings.",
     "Valore della manopola assegnabile: cambia il parametro scelto nelle impostazioni dei controller."),
    (r"Knob Function", None, "What the panel knobs control for this sound.", "Che cosa controllano le manopole del pannello per questo suono."),
    # ---- Effects ----
    (r"InsFX Connection|Effects Connection", None, "How Insertion A and B are connected: in parallel, or one after the other.",
     "Come sono collegate le Insertion A e B: in parallelo o una dopo l'altra."),
    (r"^(InsA|InsB|Type)$", r"Effects|Insert", "Effect type of this block. Thru or Off bypasses it.", "Tipo di effetto di questo blocco. Thru o Off lo esclude."),
    # ---- EQ ----
    (r"Freq", r"EQ|Equalizer|MEQ", "Centre or corner frequency of the equalizer band.", "Frequenza centrale o di taglio della banda dell'equalizzatore."),
    (r"Gain", r"EQ|Equalizer|MEQ", "Boost or cut of the equalizer band, in dB.", "Aumento o riduzione della banda dell'equalizzatore, in dB."),
    (r"^Q$|Mid Q", None, "Width of the equalizer band: high values affect a narrower range.", "Larghezza della banda dell'equalizzatore: valori alti agiscono su un intervallo più stretto."),
    (r"^(Low|Low Mid|High Mid|High)$", r"Equalizer|EQ", "Overall adjustment of this frequency range.", "Regolazione complessiva di questa zona di frequenze."),
    # ---- Selection ----
    (r"^Cat$", None, "Main category of the sound, used by Category Search on the instrument.", "Categoria principale del suono, usata dalla Category Search dello strumento."),
    (r"Sub category|Category \(Sub\)", None, "Sub category within the main category.", "Sottocategoria all'interno della categoria principale."),
    # ---- Parts / zones ----
    (r"^Voice$", None, "Voice played by the part or zone: bank and number.", "Voce suonata dalla parte o dalla zona: banco e numero."),
    (r"Receive Channel|^Channel$|MIDI Out Channel", None, "MIDI channel of the part or zone.", "Canale MIDI della parte o della zona."),
    (r"Element Group Number|Alternate Group|Rcv Note Off|Key Assign", r"", "Parameter described only in the Data List: its effect on normal voices is still to be checked on the instrument.",
     "Parametro descritto solo nella Data List: il suo effetto sulle voci normali è ancora da verificare sullo strumento."),
]

out = [{"name": n, "section": s or "", "en": en, "it": it} for n, s, en, it in H]
dest = Path(__file__).resolve().parent.parent / "app" / "resources" / "param_help.json"
dest.write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding="utf-8")
print(f"{dest.name}: {len(out)} descrizioni")
