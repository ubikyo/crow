# Crow

Télécommande domotique rotative pour Home Assistant, basée sur l'Elecrow
CrowPanel 2.1" (ESP32-S3, écran rond 480 × 480, molette avec bouton).
Firmware ESPHome + LVGL ; interface en français, utilisable entièrement à la molette.

> Statut : développement (`0.2.0-dev`). Moteur de navigation et menu de démonstration ;
> aucune action Home Assistant pour l'instant.

## Contenu du dépôt

| Chemin | Rôle |
|---|---|
| `packages/crowpanel_2_1.yaml` | Configuration matérielle (écran ST7701S, I2C, PCF8574, molette, rétroéclairage) |
| `packages/ui/startup.yaml` | Interface LVGL (écran réutilisable) et branchement du moteur `crow` |
| `packages/ui/demo_menu.yaml` | Menu de démonstration pour tester la navigation (provisoire) |
| `packages/debug.yaml` | Optionnel, développement : mémoire, temps de boucle, durée des rafraîchissements LVGL |
| `components/crow/` | Composant externe ESPHome : moteur de navigation C++, schéma YAML, table MDI 7.4.47 |
| `assets/fonts/` | Polices locales à version figée et licences (voir `assets/fonts/README.md`) |
| `examples/iot-crow-local.yaml` | Configuration de compilation locale depuis la copie de travail |

## Utilisation dans Home Assistant (ESPHome Device Builder)

Ajouter au YAML du périphérique (Wi-Fi, clé API et secrets restent dans Home Assistant) :

```yaml
packages:
  crow:
    url: https://github.com/ubikyo/crow.git
    ref: dev
    refresh: always
    files:
      - packages/crowpanel_2_1.yaml
      - packages/ui/startup.yaml
      - packages/ui/demo_menu.yaml   # provisoire
      # - packages/debug.yaml   # diagnostics, développement uniquement

external_components:
  - source: github://ubikyo/crow@dev
    components:
      - crow
    refresh: 0s

crow:
  id: crow_main
```

En production, remplacer `dev` par un tag de version.

## Navigation

| Geste | Action |
|---|---|
| Rotation horaire / antihoraire | Élément suivant / précédent (en boucle) |
| Appui court | Entrer dans l'élément sélectionné |
| Appui long (600 ms) | Retour au niveau précédent |
| Inactivité 30 s | Retour à l'accueil |
| Inactivité 60 s | Extinction du rétroéclairage ; la molette ou le bouton rallume sans exécuter d'action |

La sélection est mémorisée à chaque niveau. Les réglages se surchargent dans le YAML
du périphérique :

```yaml
crow:
  id: crow_main
  long_press: 600ms
  menu_timeout: 30s      # 0s pour désactiver
  screen_timeout: 60s    # 0s pour désactiver
```

Les icônes s'écrivent `mdi:<nom>` (Material Design Icons 7.4.47). La compilation échoue
avec un message explicite si une icône est inconnue ou absente de la police `crow_font_icons`,
ou si un caractère d'un titre n'est pas compilé.

## Compilation locale (DevContainer)

```bash
cp examples/secrets.example.yaml examples/secrets.yaml   # puis renseigner les valeurs
esphome config  examples/iot-crow-local.yaml
esphome compile examples/iot-crow-local.yaml
```

Utiliser la même version d'ESPHome que Home Assistant (actuellement 2026.11.2).

## Licences

Polices : Montserrat (SIL OFL 1.1) et Material Design Icons (Pictogrammers Free License),
voir `assets/fonts/`.
