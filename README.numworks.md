# Portage NumWorks de SRB2 — état

## Ce qui marche maintenant

La cible **mini** produit un vrai `.nwa` / `.bin` NumWorks (EADK) :

```sh
# Windows (MSYS/mingw32-make)
mingw32-make -f Makefile.numworks mini-check NWLINK='npx --yes nwlink@1.0.0'
# CI / Linux
make -f Makefile.numworks mini-check NWLINK=nwlink
```

Artefacts vérifiés localement :

- `output/mini.nwa` — 7,8 Ko, nom d'app `SRB2`
- `output/mini.bin` — 6,4 Ko (limite flash du Makefile : 2 031 616 octets)

C'est un écran titre SRB2 + un petit sprite déplaçable aux flèches (Home/Back pour quitter). Ça valide la chaîne EADK, l'icône, le clavier et le lien `nwlink nwa-bin`.

## Pourquoi le moteur SRB2 complet ne peut pas finir sur NumWorks

La cible `all` compile maintenant tous les objets et produit `output/srb2.nwa` (lien relocatable EADK), mais `nwlink nwa-bin` échoue :

- `arm-none-eabi-size output/srb2.nwa` après réduction des tables : `text 1796943`, `data 680907`, **`bss 1361890`**
- `nwlink nwa-bin` échoue encore : `cannot move location counter backwards (from 201f160c to 20040000)` — data+bss ≈ 2,0 Mo, la RAM app est limitée à ~256 Ko (`0x20040000`)
- `text` passe sous la limite `.bin` du Makefile (2 031 616 octets), mais RAM = data+bss reste impossible

Gros postes restants : `spriteinfo` ≈ 215 Ko (après `MAXFRAMENUM=64`), `colormix_lut` ≈ 132 Ko, `mobjHookIds` ≈ 97 Ko, `emblemlocations` ≈ 68 Ko, `ffloor` ≈ 62 Ko, `con_buffer` ≈ 32 Ko, `actionsoverridden` ≈ 32 Ko, plus `data` non-const (`finesine`, `finetangent`, `S_sfx`, `spr2names`, `skincolors`, `gametypedesc`…). Ça demanderait de réécrire/condenser le moteur, pas seulement finir `src/port/`.

## Corrections faites dans cette branche

- `Makefile.numworks` : build Windows/mingw (`mingw32-make`), suppression des `echo`/`mkdir` non exécutables hors MSYS, `ARCH` sans guillemets, cible `mini` + `mini-check`.
- `src/info.h`, `src/info.c` : `sprnames` rendu `const` cohérent ; `P_PatchInfoTables()` ne touche plus les tables `const` en flash sous `NUMWORKS`.
- `src/p_enemy.c`, `src/p_mobj.c`, `src/p_user.c` : écritures temporaires dans `mobjinfo[]` (const en flash) neutralisées sous `NUMWORKS`.
- `src/tables.h` : `finecosine` déclaré `const extern` comme dans `tables.c`.
- `src/lua_inputlib.c` : `I_GetCursorPosition(INT32*, INT32*)` appelé avec `INT32`.
- Réductions `NUMWORKS` : `NUMMOBJFREESLOTS 16`, `MAXTAGS 1023`, waypoints `16×16`, `MAXFFLOORS 8`, `MAXFRAMENUM 64` (BSS 5,58 Mo → 1,36 Mo).
- `numworks/mini.c` : démo EADK fonctionnelle.
- `.github/workflows/build-numworks.yml` : build/publie `mini.nwa` / `mini.bin`.

## Reste à faire pour un vrai jeu SRB2 jouable

Il faudrait un demake (moteur 2D simplifié, assets propres ou WAD réduit embarqué via `--external-data`), pas le moteur Doom Legacy complet. La couche `src/port/` existante (`i_main`, `i_system`, `i_sound`, `i_threads`, `filesrch`, `dehacked`) est une bonne base, mais il manque encore `i_video`/`i_input` et les données WAD.
