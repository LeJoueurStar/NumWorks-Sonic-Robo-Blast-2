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

- `arm-none-eabi-size output/srb2.nwa` : `text 2164853`, `data 680907`, **`bss 5577858`**
- RAM disponible pour une app : ordre de 256 Ko (`nwlink nwa-bin` échoue avec « cannot move location counter backwards » ; même avec `--ram-start 0x24000000 --ram-length 524288`, 5,5 Mo de BSS ne tiennent pas)
- `text` seul dépasse déjà la limite `.bin` du Makefile (2 031 616 octets)

Les gros postes sont des tableaux statiques du moteur (ex. `spriteinfo` ≈ 2,9 Mo de BSS, `states`/`mobjinfo` en flash ≈ 300 Ko, `waypoints`, `tags_*`, `ffloor`, etc.). Réduire ça voudrait dire réécrire le moteur, pas juste terminer la couche `src/port/`.

## Corrections faites dans cette branche

- `Makefile.numworks` : build Windows/mingw (`mingw32-make`), suppression des `echo`/`mkdir` non exécutables hors MSYS, `ARCH` sans guillemets, cible `mini` + `mini-check`.
- `src/info.h`, `src/info.c` : `sprnames` rendu `const` cohérent ; `P_PatchInfoTables()` ne touche plus les tables `const` en flash sous `NUMWORKS`.
- `src/p_enemy.c`, `src/p_mobj.c`, `src/p_user.c` : écritures temporaires dans `mobjinfo[]` (const en flash) neutralisées sous `NUMWORKS`.
- `src/tables.h` : `finecosine` déclaré `const extern` comme dans `tables.c`.
- `src/lua_inputlib.c` : `I_GetCursorPosition(INT32*, INT32*)` appelé avec `INT32`.
- `numworks/mini.c` : démo EADK fonctionnelle.
- `.github/workflows/build-numworks.yml` : build/publie `mini.nwa` / `mini.bin`.

## Reste à faire pour un vrai jeu SRB2 jouable

Il faudrait un demake (moteur 2D simplifié, assets propres ou WAD réduit embarqué via `--external-data`), pas le moteur Doom Legacy complet. La couche `src/port/` existante (`i_main`, `i_system`, `i_sound`, `i_threads`, `filesrch`, `dehacked`) est une bonne base, mais il manque encore `i_video`/`i_input` et les données WAD.
