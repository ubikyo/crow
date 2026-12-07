# Crow

Télécommande domotique rotative pour Home Assistant, basée sur l'Elecrow
CrowPanel 2.1" (ESP32-S3, écran rond 480 × 480, molette avec bouton).
Firmware ESPHome + LVGL ; interface en français, utilisable entièrement à la molette.

> Statut : développement (`0.3.0-dev`). Navigation et éclairage (états Home Assistant,
> allumage / extinction). Chauffage et alarme : entrées provisoires sans action.

## Contenu du dépôt

| Chemin | Rôle |
|---|---|
| `packages/crowpanel_2_1.yaml` | Configuration matérielle (écran ST7701S, I2C, PCF8574, molette, rétroéclairage) |
| `packages/ui/startup.yaml` | Interface LVGL (écran réutilisable) et branchement du moteur `crow` |
| `packages/ui/demo_menu.yaml` | Entrées provisoires Chauffage / Alarme, en attendant leurs modules |
| `packages/debug.yaml` | Optionnel, développement : mémoire, temps de boucle, durée des rafraîchissements LVGL |
| `components/crow/` | Composant externe ESPHome : moteur de navigation C++, schéma YAML, table MDI 7.4.47 |
| `components/crow_light/` | Module éclairage : pièces, lumières, états et commandes Home Assistant |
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
      - crow_light
    refresh: 0s

crow:
  id: crow_main

crow_light:
  rooms:
    - name: "Salon"
      icon: mdi:sofa
      entities:
        - name: "Plafonnier"
          entity_id: light.salon_plafonnier   # vos entités
          icon: mdi:ceiling-light
```

Dans Home Assistant, activer l'option **« Autoriser l'appareil à effectuer des actions
Home Assistant »** de l'appareil (Paramètres > Appareils et services > ESPHome > iot-crow >
Configurer) : sans elle, les commandes d'éclairage sont ignorées.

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
  reverse_rotation: true # sens de la molette (true pour le CrowPanel 2.1)
  long_press: 600ms
  menu_timeout: 30s      # 0s pour désactiver
  screen_timeout: 60s    # 0s pour désactiver
```

Les icônes s'écrivent `mdi:<nom>` (Material Design Icons 7.4.47). La compilation échoue
avec un message explicite si une icône est inconnue ou absente de la police `crow_font_icons`,
ou si un caractère d'un titre n'est pas compilé.

## Éclairage (`crow_light`)

Accueil > Éclairage > pièce > lumière. Chaque lumière affiche l'état **confirmé par Home
Assistant** avec un interrupteur graphique : disque jaune et interrupteur vert ON, disque
gris et interrupteur gris OFF, « Indisponible » si l'entité est indisponible ou si Home
Assistant est déconnecté (commande désactivée). Rien n'est envoyé pendant le défilement.

- Lumière simple : un appui court envoie `homeassistant.turn_on` / `turn_off` selon l'état
  confirmé ; l'interrupteur est grisé jusqu'au retour de l'état (5 s au plus).
- Lumière `dimmable: true` : un appui court ouvre le **curseur rotatif** (arc de 270° sur le
  bord, pourcentage au centre). Rotation = ±5 % (0 % éteint), envoyé par `light.turn_on`
  `brightness_pct` quand la molette s'arrête (350 ms) ou toutes les 800 ms pendant la rotation ;
  appui court = allumer / éteindre ; appui long = retour.

| Option | Défaut | |
|---|---|---|
| `name` | `Éclairage` | Nom de la catégorie |
| `icon` | `mdi:lightbulb` | |
| `color` | `0xEAB308` | |
| `rooms[].name` / `icon` | — / `mdi:home` | Pièce |
| `rooms[].entities[].name` / `entity_id` / `icon` | — / — / `mdi:lightbulb` | Domaines `light`, `switch`, `input_boolean` |
| `rooms[].entities[].dimmable` | `false` | Curseur de luminosité (`light.*` uniquement) |

Icônes déjà compilées : voir `crow_font_icons` dans `packages/ui/startup.yaml`
(pièces, lampes, chauffage, alarme). Pour une autre icône, la compilation indique la ligne
à ajouter, par exemple dans le YAML du périphérique :

```yaml
font:
  - id: !extend crow_font_icons
    glyphs:
      - "\U000F078F" # mdi-alarm-light
```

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
