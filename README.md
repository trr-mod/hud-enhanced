# HUD Enchanted

Più informazioni sullo schermo mentre giochi, ognuna da accendere e spegnere: il cronometro del livello con il tuo tempo migliore, i segreti,
le uccisioni e gli oggetti raccolti, i numeri sulle barre, la salute del nemico a cui Lara mira e i danni sopra i nemici. È una mod per TR Mod
Loader e **Tomb Raider I-III Remastered**.

Versione 0.5.

## Giochi

| Gioco | Cartella | Stato |
|---|---|---|
| Tomb Raider I | `1` | da provare nel gioco |
| Tomb Raider II | `2` | da provare nel gioco |
| Tomb Raider III | `3` | da provare nel gioco |

## Installare

Scarica lo zip dell'ultima versione dalle [Release](../../releases/latest) ed estrailo in una cartella qualsiasi, non in quella del gioco.

Serve prima **TR Mod Loader 0.14.1 o successivo** (repository `tr-mod-loader`). Poi, a gioco chiuso:

1. copia il contenuto di `dist\1` nella cartella `1` del gioco per Tomb Raider I, quello di `dist\2` nella `2` per il II
   e quello di `dist\3` nella `3` per il III: `hud.dll` finisce in `mods`;
2. se usi Selezione livello (`levels.dll`), aggiornala alla versione 0.9 o successiva: fino alla 0.6 aveva un cronometro suo, e ne vedresti due;
3. avvia il gioco, premi F11, apri "Loader e mod" e accendi `hud.dll`;
4. riavvia il gioco.

La prima volta la mod riprende da Selezione livello i tempi migliori e le scelte sul cronometro. I file di quella mod non vengono toccati.

## Usare

Con F11, alla pagina "HUD Enchanted", dalla schermata del titolo o mentre giochi:

| Informazioni | |
|---|---|
| Posizione delle informazioni | fissa o dinamica, una sola scelta per tutte quelle qui sotto (vedi più avanti) |
| Dove sullo schermo | in alto o in basso, a sinistra, al centro o a destra |
| Cronometro | il tempo del livello |
| Tempo migliore (PB) | il tuo tempo migliore nel livello |
| Segreti, Uccisioni, Oggetti | una voce ciascuno: quanti ne hai trovati, su quanti ce ne sono nel livello |
| Visualizza PB | apre l'elenco dei tempi migliori, uno per ogni livello, anche quelli bonus: prima quello in una nuova partita e, dopo un `+`, quello in Nuova partita +. Esc riporta alla pagina della mod |

| Barre e nemici | |
|---|---|
| Numeri sulle barre | su ogni barra, il valore attuale e quello massimo |
| Barra della salute sul bersaglio | una piccola barra sopra il nemico a cui Lara mira |
| Numeri dei danni | i punti vita che un nemico perde salgono sopra di lui |

Le informazioni accese stanno una sotto l'altra, nell'ordine del menu; ognuna si può vedere anche da sola. Chi aggiorna dalla 0.4 ritrova le sue
scelte; se il cronometro era nascosto, le informazioni partono tutte spente.

### Cronometro

Mostra il tempo del livello, lo stesso che il gioco conta per le statistiche. Come le altre informazioni si vede in tutti i livelli, non nella
casa di Lara.

### Segreti, uccisioni, oggetti

Una riga ciascuno, con `trovati / totale`. Quando una è completa i numeri cambiano colore. Una riga manca se nel livello non c'è nulla da
contare, per esempio i segreti in Caverna del Meteorite.

Segreti e oggetti, con i loro totali, sono quelli delle statistiche del gioco. Anche le uccisioni sono quelle delle statistiche, cioè solo quelle
fatte da Lara con le armi, ma il gioco non dice quanti nemici ci sono. Il totale lo calcola la mod: i nemici già uccisi più quelli ancora vivi. Perciò:

- scende di uno se un nemico muore senza le armi di Lara (una trappola, un altro nemico) o se ne va, come Pierre nel I;
- sale quando il gioco crea un nemico durante il livello, o ne fa arrivare uno che nel livello c'è ma che nessun meccanismo richiama;
- non conta chi non attacca Lara per primo: i monaci del II e, nel III, i soldati del Luogo dello Schianto, i prigionieri e, fuori da Nuova partita +,
  le guardie con il lanciafiamme delle Miniere della RX-Tech. Se Lara ne uccide uno conta sia tra le uccisioni sia nel totale; quelli del III entrano nel totale
  già quando li ferisce;
- non conta Sophia nel III, che le armi non uccidono.

### Posizione delle informazioni

Tutte le informazioni si muovono insieme e non coprono le barre del gioco (salute, aria, scatto, freddo, e in basso al centro quella dei
nemici più forti) né il numero delle munizioni. La posizione può essere:

- **fissa**: lascia sempre libero il posto delle barre e delle munizioni, anche quando non ci sono, e non si muove mai. In alto a
  destra è subito sotto le barre, a sinistra del numero delle munizioni;
- **dinamica**: è al bordo dello schermo e si sposta solo quanto serve, finché c'è una barra o il numero delle munizioni; quando spariscono torna
  al suo posto dopo poco più di mezzo secondo. Se un'altra mod occupa il punto in cui il gioco disegna le barre resta come quella fissa, e
  `loader.log` lo dice.

Nel III con la grafica classica le munizioni sono in basso a destra: se lì ci sono tante informazioni da arrivarci, la posizione fissa è a sinistra delle
munizioni e quella dinamica sale sopra di loro quando compaiono.

I numeri sulle barre, la barra sul bersaglio e i danni non dipendono da questa scelta: seguono le barre e i nemici.

### Numeri sulle barre

Al centro di ogni barra che il gioco mostra c'è `attuale / massimo`, con i valori che usa il gioco:

| Barra | Massimo |
|---|---|
| salute | 1000 |
| aria | 1800, cioè 60 secondi |
| scatto (III) | 120, cioè 4 secondi |
| freddo (III) | 600 |
| nemici più forti | i punti vita di quel nemico |

Nelle sfide i massimi sono quelli della sfida. I numeri compaiono e spariscono con la barra. Se un'altra mod occupa il punto in cui il gioco
disegna le barre non si vedono, e `loader.log` lo dice.

### Barra della salute sul bersaglio

Sopra la testa del nemico a cui mirano le armi di Lara c'è una piccola barra rossa con la salute che gli resta. Vale per tutti i nemici, anche
quelli che hanno già la barra grande in basso. Se i numeri sulle barre sono accesi, ha anche `attuale / massimo`.

Quando Lara smette di mirare, o il nemico muore, la barra svanisce in poco più di mezzo secondo; se Lara cambia bersaglio passa subito al
nuovo. Come i numeri dei danni, non c'è per chi non perde davvero punti vita, e non si vede se un'altra mod occupa il punto in cui il gioco
disegna le barre.

### Numeri dei danni

Ogni volta che un nemico è colpito, da Lara, da una trappola o da un altro nemico, il numero dei punti vita che ha perso sale sopra di lui
e svanisce in circa un secondo. Quello del colpo che uccide è più grande e rosso.

- I colpi quasi insieme, come i pallini del fucile o una raffica, sono un numero solo.
- Il numero è il danno del colpo, anche se al nemico restava meno. Se il nemico esplode è invece quanto gli restava.
- Si vede solo per il nemico a cui Lara mira e per quelli che lei o l'inquadratura hanno davanti, non per chi combatte dietro un muro.
- Chi per il gioco non perde davvero punti vita non ha numeri: nel I il doppio di Lara, nel III Sophia e, finché non si trasforma, Tony.

### Tempi migliori

Un tempo conta quando il gioco considera completato il livello, anche con il cronometro o il PB nascosti. Se dopo il livello c'è un filmato, è alla
fine di quello. Ogni livello ne ha due, uno per la nuova partita e uno per la Nuova partita +; i livelli dove la Nuova partita + non esiste
ne hanno uno solo. Sullo schermo c'è quello del tipo di partita che stai giocando.

Non contano le sfide, né un livello lasciato o ricominciato con Selezione livello. Se carichi un salvataggio, il tempo riparte da quello del
salvataggio, come nelle statistiche. Anche un livello saltato con un trucco conta come finito.

I tempi sono in `mods\hud\times.txt`, un file per ogni gioco: il numero del livello, seguito da `+` per la Nuova partita +, e il tempo. Per
dimenticarne uno, a gioco chiuso, cancella la sua riga. Finché quel file non c'è, cioè fino al primo tempo nuovo, valgono quelli in
`mods\levels\times.txt`.

## Lingue

Nel codice i testi sono in inglese; le traduzioni sono in `lang\`, un file per lingua con righe `inglese = traduzione`, per
tutte le lingue del gioco. Il loader li mostra nella lingua del gioco. I nomi dei livelli sono quelli ufficiali. `build.ps1` controlla che i testi corrispondano al codice.

## Compilare

Serve solo PowerShell 7.

    .\build.ps1          # crea hud.dll in dist\1\mods, dist\2\mods e dist\3\mods
    .\build.ps1 -Test    # la crea ed esegue le prove

Il compilatore è quello di `tr-mod-loader`, se quella repository è nella cartella accanto e l'ha già scaricato; altrimenti
viene scaricato in `.toolchain\` (circa 180 MB, 700 su disco). Non installa nulla: per toglierlo basta cancellare la cartella.

Le prove usano il codice di una copia dei tre giochi che non vengono avviati (il gioco vero e proprio è simulato): finiscono ogni livello e, in
un piccolo livello fatto apposta, controllano i numeri sulle barre, la barra sul bersaglio, i danni e i contatori. Poi caricano la mod nel loader compilato, da sola e insieme
alle altre mod che trovano compilate nelle cartelle accanto. Servono il gioco (la sua cartella viene solo letta) e `tr-mod-loader` compilato;
se manca qualcosa viene saltato. In `build\run-...` restano le immagini di quello che la mod disegna.

`sdk\` è una copia di quella del loader. Per aggiornarla, con le due repository affiancate: `.\tools\update-sdk.ps1`. Una mod
compilata con un SDK più nuovo del loader installato non parte, e il menu lo dice.

### Aggiungere un'informazione

Ognuna è un file in `src\` come `clock.cpp`: aggiunge le sue voci al menu e la sua vista, e `hud.cpp` la chiama. Dove il gioco disegna barre e
munizioni lo dice `bars.h`, dove cade sullo schermo un punto del livello `scene.h`, chi e che cosa c'è nel livello `items.h`, quando un livello è
finito `finish.h`; gli indirizzi nei tre giochi sono in `games.h`.

## Pubblicare una versione

1. Cambia la versione in `src\hud.cpp` (`TRML_MOD`), in `src\hud.rc` (due volte) e in questo README ("Versione ..."): se non coincidono, `build.ps1` si ferma e lo dice.
2. Prova con `.\build.ps1 -Test` e nel gioco: su GitHub il gioco non c'è, e le prove che ne hanno bisogno vengono saltate.
3. Fai il commit e il push su `main`.

GitHub compila, esegue le altre prove e pubblica la versione tra le [Release](../../releases), con il tag `v<versione>`, lo zip di
`dist` e l'elenco dei commit dalla versione precedente. Un push che non cambia la versione non pubblica nulla. Il lavoro è in
[release.yml](.github/workflows/release.yml); lo stesso zip si fa qui con `.\tools\package.ps1`, che lo mette in `build\`.

## Cartelle

| | |
|---|---|
| `src` | la mod |
| `lang` | le traduzioni |
| `sdk` | l'interfaccia con il loader |
| `tests` | le prove |
| `tools` | il compilatore, il controllo delle traduzioni, la versione e lo zip, `update-sdk.ps1` |

## Licenza

Da scegliere. I file di `sdk` vengono da TR Mod Loader e sono MIT: vedi `sdk\LICENSE`.
