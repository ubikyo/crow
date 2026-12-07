# Polices embarquées

Fichiers locaux à version figée : aucune dépendance réseau à la compilation.
Les chemins sont résolus relativement aux packages YAML (`../../assets/fonts/...`),
y compris lorsque Home Assistant récupère le dépôt depuis GitHub.

| Fichier | Origine | Version | Licence |
|---|---|---|---|
| `Montserrat-SemiBold.ttf` | [JulietaUla/Montserrat](https://github.com/JulietaUla/Montserrat) `fonts/ttf/`, tag `v7.222` | 7.222 | SIL OFL 1.1 — `Montserrat-OFL.txt` |
| `materialdesignicons-webfont-7.4.47.ttf` | paquet npm [`@mdi/font@7.4.47`](https://www.npmjs.com/package/@mdi/font/v/7.4.47) `fonts/` | 7.4.47 | Pictogrammers Free License — `MaterialDesignIcons-LICENSE.txt` |

SHA-256 :

```text
49fbfce003ad1692d7c9a6502791577088c12c50088d4caa27dbbfe540ad9d13  Montserrat-SemiBold.ttf
61e8aba5a4e981fe22cf7c8e8bcdbea00476e75c62c37f01bf7ee33361d68428  materialdesignicons-webfont-7.4.47.ttf
```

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
à ajouter (dans `packages/ui/startup.yaml` ou via `- id: !extend crow_font_icons`). Ne pas utiliser les symboles intégrés à
Montserrat/LVGL (`LV_SYMBOL_*`) : ce ne sont pas des icônes MDI.
