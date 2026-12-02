# Todo — OpenModel, branch Thermo2D

Stato al 2026-12-02. Ultimo commit del branch: `6373798`.
Legenda: [x] fatto · [ ] da fare · [~] fatto nel codice, non verificato

## Termica 2D

### Fatto
- [x] Solver strutturato (quad bilineari, fori per centroide), Picard per k(T) e irraggiamento
- [x] Solver su triangoli lineari con quadratura a 3 punti
- [x] Criterio 3D→2D, default `biotLimit = 0.02`
- [x] Script strutturato `analysis heat 2d` con errori per riga
- [x] Script mesh `analysis heat 2d mesh`: geometry step, material, boundary, heat, initial, job, step
- [x] Gmsh: annulus e import STEP di una faccia piana (OpenCASCADE)
- [x] `kT=` nello script mesh: k(T) = k (1 + kT T) (`683aea4`)
- [x] Avviso per theta < 1/2, nel parser e nella risposta JSON (`89f367d`)
- [x] Assialsimmetria r–z nel solver a triangoli, `analysis heat 2d mesh axisymmetric` (`6373798`)
- [x] Comando CLI `openmodel heat2d` (ramo strutturato)

### Da fare
- [~] Viewer 2D dei risultati di una mesh Gmsh in GUI: il codice (`heat2dDraw`) disegna già i triangoli; manca la prova con una mesh reale nel pannello
- [x] Test CLI end-to-end del ramo mesh di `openmodel heat2d` (`openmodel_cli_heat2d_mesh`, esempio `examples/heat2d/annulus_mesh.txt`)
- [ ] Ordine di convergenza sull'anello: misurato 1.54, atteso 2. Capire se è il riferimento Gmsh (h=0.008) o il solver
- [ ] Confronto con CalculiX: dimostrare lo scarto di 4.5e-6 K con un test ripetibile
- [ ] `kT=`: test a livello di soluzione (oggi solo parser)
- [ ] Assialsimmetria: il solver strutturato resta planare (decidere se serve)
- [ ] Import STEP da altri CAD: servono file di prova prodotti da altri programmi
- [ ] ASan/UBSan sul codice nuovo di Heat 2D
- [ ] Elementi triangolari o quadratici nel solver strutturato: rinviato, non necessario per ora

## Termica 1D
- [ ] Riverificare la lista dei limiti e del backlog della 1D (non l'ho controllata in questa sessione)

## WebUI e GUI
- [ ] Build MSVC di `openmodel-webui` con VS2026 (fix C++23 in `07ecd54`): conferma dell'utente
- [ ] Pannello Heat 2D aperto e provato su Windows
- [~] Warning theta visibili nel pannello GUI: il messaggio contiene `Warning:`, non ancora provato in pannello
- [ ] Icona di finestra su Linux (`webui_set_icon_file`): verificare con un window manager reale
- [ ] Icona dell'eseguibile su Windows (`openmodel-webui.rc`): compilare con MSVC

## Logo e icona
- [x] Logo con "C++" sulla faccia superiore (`bccf6c5`)
- [x] Icona dell'app dal logo: favicon SVG con PNG incorporato, copia accanto all'eseguibile, installazione (`0812100`)

## Build e test
- [x] Build completa del progetto e suite di test completa: 105/105 test passano (2026-12-02)
- [ ] Build della WebUI su main dopo l'applicazione della patch

## Git e consegna
- [ ] Patch per `main`: rigenerare dopo ogni nuovo commit. Generata oggi da `origin/main..HEAD` (20 commit, merge escluso), applicata con successo su `main` in un clone di prova
- [ ] Hook "Branch unpushed commits": falso positivo. Il clone non ha il ref `origin/Thermo2D` perché il refspec di fetch copre solo `main`. Decidere se correggere la configurazione del clone
