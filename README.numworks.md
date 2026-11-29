# Portage NumWorks de SRB2 — état

## Jeu 3D complet installable (livrable)

Le moteur SRB2 complet ne tient pas en RAM/flash d’une app NumWorks (voir plus bas), donc la branche fournit un **vrai jeu 3D complet** dans l’esprit SRB2, compilé en `.nwa`/`.bin` installable :

```sh
# Windows (MSYS/mingw32-make)
mingw32-make -f Makefile.numworks game-check NWLINK='npx --yes nwlink@1.0.0'
# CI / Linux
make -f Makefile.numworks game-check NWLINK=nwlink
```

Artefacts vérifiés localement :

- `output/game.nwa` — nom d’app `SRB2` (`nwlink nwa-name`)
- `output/game.bin` — **15 688 octets** (limite flash : 2 031 616 octets)
- `arm-none-eabi-size output/game.nwa` : `text 9526`, `data 5970`, `bss 13832` → `nwa-bin --ram-length 133652` réussit (data+bss = **19 802 o**, dans les ~130 Ko réservés aux apps tierces). Rendu **plein écran 320×240 par bandes de 16 lignes** (tampon `320×16` = 10 240 o, pas de framebuffer 150 Ko), technique reprise de Mason363/NumPlay et NumWorks-Super-Mario-64. Fichiers : `game.nwa` = 21 364 o, `game.bin` = 15 688 o, nom `SRB2`.

Gameplay : écran titre, course 3D en caméra poursuite (**rendu plein écran 320×240**, bandes de 16 lignes poussées avec `eadk_display_push_rect`, inspiré de NumPlay/SM64), sol vallonné, anneaux à ramasser (perdus si touché), ressorts, ennemis à éviter ou détruire en roulade/saut, goal, game over/retry, HUD anneaux/vitesse/temps. Contrôles : flèches (tourner/avancer/freiner), `OK` saut/jouer/recommencer, `Shift` roulade, `Home`/`Back` quitter.

## Ce qui marche aussi

La cible **mini** produit un vrai `.nwa` / `.bin` NumWorks (EADK) minimal :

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
- `nwlink nwa-bin --ram-length 133652` échoue encore : `cannot move location counter backwards (from 201f160c to 20040000)` — data+bss ≈ 2,0 Mo, la RAM app tierce est ~130 Ko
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
- `numworks/srb2.c` : jeu 3D complet installable (renderer logiciel, sol, anneaux, ressorts, ennemis, goal).
- `.github/workflows/build-numworks.yml` : build/publie `game.nwa` / `game.bin`.

## Limite exacte

Le portage du moteur SRB2 original reste impossible sur N0120 sans le réécrire : RAM app tierce ~130 Ko vs data+bss ~2 Mo. La suite réaliste serait un demake 3D plus gros (plusieurs actes, assets externes via `--external-data`), pas le moteur Doom Legacy complet.
