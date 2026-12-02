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
- [x] Ordine di convergenza sull'anello: l'1.54 era pre-asintotico. Confronto con la soluzione esatta (non con il riferimento Gmsh): 0.0459 → 0.0158 → 0.00398 per h = 0.05, 0.025, 0.0125; ordine 1.99 tra gli ultimi due; errore sul bordo a precisione di macchina. Verificato in `heat2d_gmsh_test`, che ora usa cinque dimensioni
- [x] Confronto con CalculiX: test CTest `heat2d_calculix_compare` (registrato se `ccx` è presente), scarto 4.53e-6 K su 404 nodi con soglia 1e-4 K
- [x] `kT=`: test a livello di soluzione `heat2d_kt_test` (anello con k(T)=1+0.01T, soluzione esatta via trasformata di Kirchhoff): errore 0.012 K, effetto di kT 2.5 K
- [x] Assialsimmetria nel solver strutturato: `analysis heat 2d axisymmetric` (x = r, asse x = 0 isolato, peso 2 pi x in volume, capacità e spigoli). Verificata con la soluzione chiusa del cilindro (T(0) = 0.250147 contro 0.25), contrasto con il planare (0.5), transitorio che converge alla stessa soluzione, rifiuti di input (`heat2d_axisymmetric_test`). ASan/UBSan puliti. Il controllo di applicabilità del thin plate resta solo planare
- [ ] Import STEP da altri CAD: servono file di prova prodotti da altri programmi
- [x] ASan/UBSan sul codice nuovo di Heat 2D: UBSan pulito su tutti i test Heat 1D/2D. ASan pulito sui test del solver; sui test Gmsh resta una perdita di 2.9 KB, one-time, nell'inizializzazione statica di OCC (STEP controller) al primo caricamento di un STEP, non per chiamata. Soppressa per le sole librerie OCC nella run di verifica, non nel repo
- [ ] Elementi triangolari o quadratici nel solver strutturato: rinviato, non necessario per ora

## Termica 1D
- [x] Riverificare la lista dei limiti e del backlog della 1D: ogni affermazione di `docs/HEAT_1D.md` controllata contro il codice. Corrette tre frasi: mesh uniforme per segmento (non globale), GUI presente (pannello "Heat 1D…"), sezioni mostrate nel viewer. Confermate: nessun controllo di stabilità, capacità costruita una volta per run, nessuna sorgente di radiazione separata, nessuna CLI, nessuna dipendenza temporale, solo solver interno, nessun confronto con CalculiX (il test controlla solo il rifiuto di `solver=calculix`). Test GUI `gui_heat1d_smoke.js`: 26/26 con backend stub, dopo aver corretto un selettore ambiguo nel test
- [~] GUI Heat 1D: verificata headless con backend stub; non nella WebUI reale (SDK assente)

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
- [x] Suite CTest dopo le modifiche di questo ciclo: 81/81 con Gmsh, FATIGUE e WebGL disattivati (2026-12-03); include `heat2d_kt_test`, `heat2d_calculix_compare` (quando `ccx` è presente) e il test di convergenza a cinque dimensioni
- [ ] Build della WebUI su main dopo l'applicazione della patch

## Git e consegna
- [x] Patch per `main`: rigenerare dopo ogni nuovo commit con `git format-patch --no-merges origin/main..HEAD`, poi applicare con `git am` su un clone fresco di `main` e confrontare l'albero con `Thermo2D`. Ultimo controllo: serie applicata pulita, albero identico a `Thermo2D` (2026-12-03). Avvisi di spazi bianchi solo nei fixture STEP preesistenti
- [ ] Hook "Branch unpushed commits": falso positivo. Il clone non ha il ref `origin/Thermo2D` perché il refspec di fetch copre solo `main`. Decidere se correggere la configurazione del clone
