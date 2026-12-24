# TR Mod Cheats

Cheat per **Tomb Raider I-III Remastered**, da accendere e spegnere dal menu di gioco. È una mod per TR Mod Loader.

Versione 1.8.

## Giochi

La stessa DLL funziona con tutti e tre i giochi.

| Gioco | Cartella | Stato |
|---|---|---|
| Tomb Raider I | `1` | funziona, provata nel gioco (build Steam 25209630) |
| Tomb Raider II | `2` | funziona, provata nel gioco (build Steam 25209630) |
| Tomb Raider III | `3` | funziona, provata nel gioco (build Steam 25209630) |

## Installare

Scarica lo zip dell'ultima versione dalle [Release](../../releases/latest) ed estrailo in una cartella qualsiasi, non in quella del gioco.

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
| Volo | Lara vola ovunque, anche sott'acqua, con i comandi del nuoto ma più veloce e senza bolle, bracciate né barra dell'ossigeno; a mezz'aria, ferma, raccoglie oggetti e tira leve come sott'acqua. Quando lo spegni, cade |
| Caduta piuma | le cadute lunghe rallentano e non fanno male; i salti normali restano uguali |
| Passo sicuro | niente scivolate: sta in piedi e cammina sui pendii ripidi |
| Doppio salto | un secondo salto in aria |
| Salto infinito | salti in aria a volontà, verso la direzione premuta; sostituisce il doppio salto |
| Scatto infinito | solo in Tomb Raider III: Lara scatta finché vuoi, senza stancarsi |
| Un colpo uccide | ogni colpo a segno di Lara uccide, con qualunque arma: proiettili, arpioni, granate, razzi |
| Munizioni infinite | sparare non consuma munizioni, con nessuna arma: ogni arma tiene quelle che ha. Un'arma scarica resta scarica: le munizioni le dà "Tutte le armi" |
| Oggetti illimitati | medikit e razzi segnalatori non calano quando li usi; se non ne hai, restano a zero. Chiavi e oggetti da usare nel livello si consumano come sempre |
| Durata razzi infinita | in Tomb Raider II e III: un razzo segnalatore acceso non si spegne, né in mano né a terra. A terra restano accesi gli ultimi 8 lanciati, i più vecchi si consumano |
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

"A prova di fuoco", "Volo", "Passo sicuro", "Un colpo uccide", "Oggetti illimitati" e "Durata razzi infinita" agganciano funzioni del gioco. Se un'altra mod le ha già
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

## Pubblicare una versione

1. Cambia la versione in `src\cheats.cpp` (`TRML_MOD`), in `src\cheats.rc` (due volte) e in questo README ("Versione ..."): se non coincidono, `build.ps1` si ferma e lo dice.
2. Prova con `.\build.ps1 -Test` e nel gioco: su GitHub il gioco non c'è, e le prove che ne hanno bisogno vengono saltate.
3. Fai il commit e il push su `main`.

GitHub compila, esegue le altre prove e pubblica la versione tra le [Release](../../releases), con il tag `v<versione>`, lo zip di
`dist` e l'elenco dei commit dalla versione precedente. Un push che non cambia la versione non pubblica nulla. Il lavoro è in
[release.yml](.github/workflows/release.yml); lo stesso zip si fa qui con `.\tools\package.ps1`, che lo mette in `build\`.

## Cartelle

| | |
|---|---|
| `src` | la mod; gli indirizzi dei giochi sono in `games.h` |
| `lang` | le traduzioni |
| `sdk` | l'interfaccia con il loader |
| `tests` | le prove |
| `tools` | il compilatore, il controllo delle traduzioni, la versione e lo zip, `update-sdk.ps1` |

## Crediti

L'ispirazione viene da [Tomb Raider Remastered Remastered](https://github.com/linerec/tr1-remastered-remastered) di
[linerec](https://github.com/linerec): da lì arrivano quasi tutti i cheat, che qui sono diventati una mod a sé, e gli indirizzi di Tomb Raider I.
Grazie per averlo pubblicato come progetto open source.

## Licenza

MIT. I cheat e gli indirizzi del gioco derivano da Tomb Raider Remastered Remastered di linerec (MIT).
