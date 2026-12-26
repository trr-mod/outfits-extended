# Outfits

Cambia il vestito di Lara quando vuoi. Puoi farle indossare:

- **tutti i vestiti del gioco**, anche quelli che non hai ancora sbloccato: per questo non serve aggiungere niente;
- **vestiti nuovi**, senza sostituire quelli del gioco: ogni pacchetto sta in una cartella sua, con il nome che vuoi, e i suoi vestiti
  sono anche negli elenchi del gioco e della modalità foto, dopo quelli originali.

È una mod per TR Mod Loader e **Tomb Raider I-III Remastered**.

Versione 0.5.

## Giochi

| Gioco | Cartella | Stato |
|---|---|---|
| Tomb Raider I | `1` | funziona, provata nel gioco (build Steam 25209630) |
| Tomb Raider II | `2` | funziona, provata nel gioco (build Steam 25209630) |
| Tomb Raider III | `3` | da provare nel gioco |

## Installare

Scarica lo zip dell'ultima versione dalle [Release](../../releases/latest) ed estrailo in una cartella qualsiasi, non in quella del gioco.

Serve prima **TR Mod Loader 0.15.0 o successivo** (repository `tr-mod-loader`). Poi, a gioco chiuso:

1. copia il contenuto di `dist\1` nella cartella `1` del gioco per Tomb Raider I, quello di `dist\2` nella `2` per il II
   e quello di `dist\3` nella `3` per il III: `outfits.dll` finisce in `mods`;
2. avvia il gioco, premi F11, apri "Loader e mod" e accendi `outfits.dll`;
3. riavvia il gioco.

## Aggiungere vestiti

Metti ogni pacchetto, così come l'hai scaricato ed estratto, in una cartella dentro `1\mods\outfits` del gioco. Per esempio:

    1\mods\outfits\Home Outfit 1159 1 2026-12-19T12-51Z oYQB3wfLj\1\ITEM\OUTFIT_TR2_GYM.TRM
    1\mods\outfits\Il mio vestito\OUTFIT_ROSSO.TRM
    1\mods\outfits\Il mio vestito\8004.DDS

Quelli in `1\mods\outfits` valgono per tutti e tre i giochi; quelli in `2\mods\outfits` e `3\mods\outfits` solo per il II e il III.
I pacchetti nuovi si vedono al prossimo avvio del gioco. **Non** copiarli in `ITEM` e `TEX`, come chiedono le loro istruzioni:
lì sostituirebbero i file del gioco.

- Vanno bene i pacchetti nati per sostituire un vestito: file `OUTFIT_....TRM` e texture `<numero>.DDS`, in qualunque sottocartella.
  Due pacchetti possono usare gli stessi nomi e gli stessi numeri, anche quelli del gioco: ognuno usa i suoi.
- Un file `.TRM` messo direttamente nella cartella del pacchetto è un vestito, comunque si chiami.
- Un pacchetto di sole texture diventa una variante del vestito del gioco a cui quelle texture appartengono.
- Mani, fondine, testa e capelli del pacchetto si vedono solo con i suoi vestiti. Le altre cose (armi da raccogliere,
  medikit, nemici) sono ignorate.
- Nel menu il vestito prende il nome del file, o quello della cartella se il file si chiama come uno del gioco. Dal nome della
  cartella sono tolti i numeri aggiunti dai siti.
- Se a un modello manca almeno metà delle texture, non viene usato e resta quello del gioco; se ne manca qualcuna, al suo posto si vede
  la più vicina. `loader.log` dice quali file sono stati esclusi o corretti, e perché.

## Usare

Premi F11 e apri la pagina "Vestiti":

| Voce | |
|---|---|
| Vestiti delle mod | acceso, i vestiti aggiunti sono negli elenchi e si possono indossare; spento, ci sono solo quelli del gioco |
| Vestito | quello che Lara indossa: prima i 44 del gioco, poi quelli aggiunti. Se lo cambi negli elenchi del gioco, cambia anche qui |
| Sempre lo stesso vestito | spento, ogni salvataggio ha il suo vestito; acceso, Lara ha sempre quello che hai scelto (vedi sotto) |
| Mani | come nel gioco, con i guanti o nude, con i vestiti aggiunti |
| Vestito successivo | un tasto che cambia vestito mentre giochi, lungo tutto l'elenco e poi da capo; all'inizio non ce n'è uno |
| Vestito precedente | lo stesso nell'altro verso; all'inizio non ce n'è uno |

I due tasti passano per tutti i vestiti: dopo l'ultimo del gioco vengono quelli aggiunti, poi di nuovo il primo. Se "Vestiti delle mod" è
spento, o non ne hai aggiunti, girano solo tra quelli del gioco. Se lo spegni mentre Lara indossa un vestito aggiunto, torna a quello del gioco.

Sotto il titolo della pagina c'è scritto quanti vestiti sono stati trovati e, se serve, perché quello scelto non si può indossare e se qualche
file è stato escluso.

### Negli elenchi del gioco

I vestiti aggiunti sono anche in fondo all'elenco dove il gioco fa cambiare i vestiti e a quello della **modalità foto**, dopo quelli
delle sfide, con il nome seguito da "(Mod)": dal primo vestito del gioco basta andare indietro per trovare l'ultimo. I nomi lunghi sono
accorciati nel mezzo. Come per gli altri, quello scelto in modalità foto vale finché non esci.

I vestiti che non hai sbloccato lì restano bloccati, come li ha fatti il gioco: per indossarli usa F11 o i tasti. La mod non sblocca niente nel
gioco: i vestiti e gli obiettivi delle sfide si ottengono come sempre.

## Vestiti e salvataggi

I vestiti seguono la partita, come fa il gioco con i suoi:

- ogni salvataggio ha il suo: se lo carichi, Lara ha il vestito che indossava quando hai salvato;
- giocando, il vestito passa da un livello al successivo. Torna quello del gioco quando il livello le dà un altro vestito (per esempio la
  muta) e quando inizi una partita nuova;
- un vestito del gioco che in quella partita puoi avere è salvato dal gioco, come sempre;
- con un vestito aggiunto, o uno del gioco che non hai ancora sbloccato, nel salvataggio c'è quello che il livello le dà, e la mod ricorda a
  parte quale indossava: le partite vanno bene anche senza la mod;
- i salvataggi fatti prima della versione 0.4 hanno il vestito del gioco: scegline un altro e salva di nuovo.

La mod non apre né cambia i salvataggi: quale vestito va con quale salvataggio è scritto, per ogni gioco, in `mods\outfits\saves.txt`.
Se togli un pacchetto, o spegni "Vestiti delle mod", i salvataggi che lo usavano hanno il vestito del gioco.

Con **Sempre lo stesso vestito** acceso, quello che scegli resta in tutte le partite e in tutti i salvataggi, del gioco o aggiunto che sia, e
non viene scritto niente in `saves.txt`. Per tornare a un vestito diverso in ogni partita, spegnilo.

L'ultima scelta è ricordata, per ogni gioco, in `mods\outfits\worn.txt`.

## Limiti

- Si vedono solo con la grafica rimasterizzata.
- Le texture devono essere come quelle del gioco: DDS BC7 di 512 × 512, con almeno 6 mipmap.
- Un livello può avere al massimo 383 texture. Se per il vestito non c'è posto, Lara tiene quello che il livello le dà e il menu lo dice.
- Con un vestito aggiunto i capelli si muovono intorno al corpo di quello del gioco che c'è sotto: con forme molto diverse possono attraversarlo.

## Lingue

Nel codice i testi sono in inglese; le traduzioni sono in `lang\`, un file per lingua con righe `inglese = traduzione` (c'è già
l'italiano). Il loader li mostra nella lingua del gioco; quelli senza traduzione restano in inglese. Per aggiungere una lingua
servono il suo file e la sua riga in fondo a `src\outfits.rc`. `build.ps1` controlla che i testi corrispondano al codice.

## Compilare

Serve solo PowerShell 7.

    .\build.ps1          # crea outfits.dll in dist\1\mods, dist\2\mods e dist\3\mods
    .\build.ps1 -Test    # la crea ed esegue le prove
    .\build.ps1 -Test -Packs <cartella>    # prova anche tutti i vestiti dei pacchetti in quella cartella

Il compilatore è quello di `tr-mod-loader`, se quella repository è nella cartella accanto e l'ha già scaricato; altrimenti
viene scaricato in `.toolchain\` (circa 180 MB, 700 su disco). Non installa nulla: per toglierlo basta cancellare la cartella.

Le prove eseguono la mod sul codice di una copia dei tre giochi che non vengono avviati (la parte che disegna è simulata: l'aspetto si
giudica solo nel gioco), e la caricano nel loader compilato. Servono il gioco
(la sua cartella viene solo letta) e `tr-mod-loader` compilato; se manca qualcosa viene saltato.

`sdk\` è una copia di quella del loader. Per aggiornarla, con le due repository affiancate: `.\tools\update-sdk.ps1`. Una mod
compilata con un SDK più nuovo del loader installato non parte, e il menu lo dice.

## Pubblicare una versione

1. Cambia la versione in `src\outfits.cpp` (`TRML_MOD`), in `src\outfits.rc` (due volte) e in questo README ("Versione ..."): se non coincidono, `build.ps1` si ferma e lo dice.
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
