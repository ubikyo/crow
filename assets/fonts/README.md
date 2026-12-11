# Polices embarquées

Fichiers locaux à version figée : aucune dépendance réseau à la compilation.
Les chemins sont résolus relativement aux packages YAML (`../../assets/fonts/...`),
y compris lorsque Home Assistant récupère le dépôt depuis GitHub.

Poppins pour le texte du carrousel, Kode Mono pour l'écran équipement (grande valeur
ON / OFF / pourcentage et nom), Manrope réservée aux futures grandes valeurs (température,
horloge ; non compilée actuellement).

| Fichier | Usage | Origine | Licence |
|---|---|---|---|
| `Poppins-Regular.ttf` | Pastille, notes (400) | [google/fonts](https://github.com/google/fonts) `ofl/poppins/`, commit `fed5da597e27464f90d03bc888ebfd428998aa36` (v4.004) | SIL OFL 1.1 — `Poppins-OFL.txt` |
| `Poppins-SemiBold.ttf` | Titre du carrousel (600) | idem | idem |
| `KodeMono-Regular.ttf` | Écran équipement : valeur et nom (400) | [isaozler/kode-mono](https://github.com/isaozler/kode-mono) `fonts/ttf/`, commit `e406ab730760dcd351f2f8d18764ab41b6eb0ab0` | SIL OFL 1.1 — `KodeMono-OFL.txt` |
| `Manrope-ExtraBold.ttf` | Réservée : température / horloge (800), non compilée | instance statique `wght=800` de `ofl/manrope/Manrope[wght].ttf`, google/fonts commit `b31870aff700ab7a1d74fa0c6887d95beb9e0037` (v4.505), générée par `fonttools varLib.instancer --static` | SIL OFL 1.1 — `Manrope-OFL.txt` (aucun nom réservé) |
| `materialdesignicons-webfont-7.4.47.ttf` | Icônes | paquet npm [`@mdi/font@7.4.47`](https://www.npmjs.com/package/@mdi/font/v/7.4.47) `fonts/` | Pictogrammers Free License — `MaterialDesignIcons-LICENSE.txt` |

SHA-256 :

```text
7e65201e9b79159e2300267cc885e16c8dcef2424cdfa09a29bfb0980a94a7ba  Poppins-Regular.ttf
d3bf1bdaf0550e83da9ac0b1d1d9fe6db086835a83aa28578e609a394b9a0286  Poppins-SemiBold.ttf
f0b869e5539849d07bdeef84531fa5ad59580d611901377d7722f0c1d9658a31  KodeMono-Regular.ttf
1e7af29e62ec0b83112297ba902063b70a51c1d23c4ae5247654616155154c17  Manrope-ExtraBold.ttf
61e8aba5a4e981fe22cf7c8e8bcdbea00476e75c62c37f01bf7ee33361d68428  materialdesignicons-webfont-7.4.47.ttf
```

Les polices de texte (Poppins, Kode Mono, Manrope) couvrent l'ASCII, les lettres accentuées françaises, œ/Œ, °,
« », ’, … et – (vérifié dans leur table `cmap`). `crow_font_value` (Kode Mono 110 px) ne compile
que les chiffres, `%`, `-`, `,`, `.`, `°`, `C`, `O`, `N`, `F` : l'étendre si un module affiche
d'autres caractères en grand.

## Icônes MDI

Les points de code proviennent de `scss/_variables.scss` du paquet `@mdi/font@7.4.47`
et ont été contrôlés dans la table `cmap` du fichier TTF :

| Icône | Point de code |
|---|---|
| `mdi-lightbulb` | U+F0335 |
| `mdi-thermometer` | U+F050F |
| `mdi-shield` | U+F0498 |

La table complète nom → point de code est dans `components/crow/mdi_7_4_47.txt`
(générée depuis `scss/_variables.scss`). Dans le menu, une icône s'écrit `mdi:<nom>` ;
si son glyphe manque dans `crow_font_icons`, la compilation échoue en indiquant la ligne
à ajouter (dans `packages/ui/startup.yaml` ou via `- id: !extend crow_font_icons`).
Ne pas utiliser les symboles intégrés aux polices de texte ou à LVGL (`LV_SYMBOL_*`) :
ce ne sont pas des icônes MDI.
