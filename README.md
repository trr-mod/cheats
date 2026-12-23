# TR Mod Cheats

Cheat per **Tomb Raider I-III Remastered**, da accendere e spegnere dal menu di gioco. È una mod per TR Mod Loader.

Versione 1.5.

## Giochi

La stessa DLL funziona con tutti e tre i giochi.

| Gioco | Cartella | Stato |
|---|---|---|
| Tomb Raider I | `1` | funziona, provata nel gioco (build Steam 25209630) |
| Tomb Raider II | `2` | funziona, provata nel gioco (build Steam 25209630) |
| Tomb Raider III | `3` | funziona, provata nel gioco (build Steam 25209630) |

## Installare

Serve prima **TR Mod Loader 0.9.0 o successivo** (repository `tr-mod-loader`; per i primi due giochi basta la 0.7.0).
Poi, a gioco chiuso:

1. copia il contenuto di `dist\1` nella cartella `1` del gioco per Tomb Raider I, quello di `dist\2` nella `2` per il II
   e quello di `dist\3` nella `3` per il III: `cheats.dll` finisce in `mods`;
2. avvia il gioco, premi F11, apri "Loader e mod" e accendi `cheats.dll`;
3. riavvia il gioco.

## I cheat

Si trovano nella pagina "Cheat" del menu (F11) e hanno effetto appena lo chiudi. Non vengono mai salvati: a ogni avvio sono
tutti spenti.

| | |
|---|---|
| God Mode | la salute resta quella che ha e non scende più, i medikit la alzano come sempre; trappole, massi e cadute non uccidono; in Tomb Raider III nemmeno il veleno e la corrente |
| Ossigeno infinito | sott'acqua il fiato non finisce; in Tomb Raider III l'acqua gelida non raffredda Lara |
| A prova di fuoco | fiamme, lanciafiamme e lava non fanno nulla, nemmeno a camminarci sopra |
| Volo | Lara nuota nell'aria, ovunque; quando lo spegni, cade |
| Caduta piuma | le cadute lunghe rallentano e non fanno male; i salti normali restano uguali |
| Passo sicuro | niente scivolate: sta in piedi e cammina sui pendii ripidi |
| Doppio salto | un secondo salto in aria |
| Salto infinito | salti in aria a volontà, verso la direzione premuta; sostituisce il doppio salto |
| Un colpo uccide | ogni colpo a segno di Lara uccide, con qualunque arma: proiettili, arpioni, granate, razzi |
| Tutte le armi | le armi che il livello ha, con munizioni |
| Tutti gli oggetti | 20 medikit e tutto ciò che è ancora nel livello, chiavi comprese; in Tomb Raider II e III anche razzi segnalatori. Restano dove sono lo Scion, i segreti del II e i manufatti del III |

Su un veicolo di Tomb Raider II o III volo, caduta piuma, passo sicuro e salti non hanno effetto finché Lara non scende. God
Mode protegge lei, non il veicolo.

"Un colpo uccide" vale per chiunque Lara colpisca, anche per chi sta dalla sua parte. Alcuni nemici seguono le regole del gioco:

- il sosia di Lara in Tomb Raider I non è toccato dal cheat: ferirlo ferisce lei;
- in Tomb Raider III, Sophia non è toccata dal cheat, e Tony si può uccidere solo quando inizia a combattere;
- chi nel gioco si rialza dopo essere caduto, come Natla o Willard, lo fa anche qui.

"Tutti gli oggetti" svuota il livello, e se poi salvi la partita resta così: conviene salvare prima, in un altro posto.

A ogni voce si può dare un tasto, in fondo alla pagina: un suono acuto dice acceso, uno grave spento. I tasti vengono salvati,
in `mods\cheats.ini`; senza menu sono l'unico modo di usare i cheat.

"A prova di fuoco", "Passo sicuro" e "Un colpo uccide" agganciano funzioni del gioco. Se un'altra mod le ha già
cambiate restano disattivati, e `loader.log` lo dice.

## Lingue

È tradotta nelle 20 lingue del gioco e segue quella scelta lì, anche se la cambi mentre giochi. I testi sono in `lang\`, un
file per lingua con righe `inglese = traduzione`, e finiscono nella DLL quando la compili. Le traduzioni non sono ancora state
rilette da chi parla quelle lingue.

## Compilare

Serve solo PowerShell 7.

    .\build.ps1          # crea cheats.dll in dist\1\mods, dist\2\mods e dist\3\mods
    .\build.ps1 -Test    # la crea ed esegue le prove

Il compilatore è quello di `tr-mod-loader`, se quella repository è nella cartella accanto e l'ha già scaricato; altrimenti
viene scaricato in `.toolchain\` (circa 180 MB, 700 su disco). Non installa nulla: per toglierlo basta cancellare la cartella.

Le prove lavorano su copie in `build\run-...`; la cartella del gioco viene solo letta. Se il gioco c'è, i cheat vengono provati
anche con le sue vere funzioni (movimento, pendii, lava, fiamme, spari, inventario), senza avviarlo, e, se c'è anche il loader
compilato, la mod viene caricata lì dentro. Quello che manca viene saltato.

In `dist` c'è una cartella per gioco, come nel gioco. Oggi la DLL è la stessa nelle tre: riconosce da sola in quale gioco si
trova. Se un giorno servisse una versione dedicata a uno solo, il suo posto c'è già.

`sdk\` è una copia di quella del loader, così la mod si compila da sola. Per aggiornarla, con le due repository affiancate:
`.\tools\update-sdk.ps1`. Una mod compilata con un SDK più nuovo del loader installato non parte, e il menu lo dice.

## Cartelle

| | |
|---|---|
| `src` | la mod; gli indirizzi dei giochi sono in `games.h` |
| `lang` | le traduzioni |
| `sdk` | l'interfaccia con il loader |
| `tests` | le prove |
| `tools` | il compilatore, il controllo delle traduzioni, `update-sdk.ps1` |

## Licenza

MIT. I cheat e gli indirizzi del gioco derivano da Tomb Raider Remastered Remastered di linerec (MIT).
