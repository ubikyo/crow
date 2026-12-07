# Crow

Télécommande domotique rotative pour Home Assistant, basée sur l'Elecrow
CrowPanel 2.1" (ESP32-S3, écran rond 480 × 480, molette avec bouton).
Firmware ESPHome + LVGL ; interface en français, utilisable entièrement à la molette.

> Statut : développement (`0.1.0-dev`). Seul le menu d'accueil est disponible.

## Contenu du dépôt

| Chemin | Rôle |
|---|---|
| `packages/crowpanel_2_1.yaml` | Configuration matérielle (écran ST7701S, I2C, PCF8574, molette, rétroéclairage) |
| `packages/ui/startup.yaml` | Interface LVGL : menu d'accueil sur écran réutilisable |
| `packages/debug.yaml` | Optionnel, développement : mémoire, temps de boucle, durée des rafraîchissements LVGL |
| `components/crow/` | Composant externe ESPHome (Python + C++) |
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
