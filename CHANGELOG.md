# Changelog

## [Unreleased]

### Modifié (0.4.0-dev)
- Navigation par pièce : pièces > types d'équipements (Éclairage, Chauffage…) > équipements.
  Les pièces des modules et de `crow: items:` sont fusionnées par nom ; `demo_menu.yaml`
  devient une pièce « Maison » (Chauffage, Alarme).
- Nouvel écran carrousel : pastille avec le nom de la pièce, icône colorée au centre,
  icônes précédente / suivante en gris à 80 % (`crow_font_icons_side`), nom en dessous.
  Disque coloré, pagination et interrupteur graphique supprimés.
- Fond noir (#000000) comme sur les maquettes ; icônes voisines gris neutre #707070.
- Écran équipement : grande valeur en Kode Mono (ON vert, OFF gris, pourcentage), nom en
  dessous, jauge verte 270° de 7 h 30 à 4 h 30 pour les lumières à variation, repère en mode
  réglage.
- Moteur : `DeviceView` / `ItemDelegate::view()` remplacent `ItemState`, `ControlView` et
  `color()` ; `find_or_add_item()` ; vue `pill`, `icon`, `icon_prev`, `icon_next`, `title`,
  `value`, `name`, `note`, `arc`, `icon_fonts`. Champ `header` des entrées supprimé.
- `crow_light` : `icon` des lumières ignoré (avertissement), plus affiché.

### Ajouté
- Police Kode Mono Regular (OFL), version figée.

### Modifié
- Look and feel aligné sur le NSPanel (thème Unifi) : fond #222E41, surfaces #192230 /
  #2E3D55, accent orange #FFA500 (interrupteur, curseur, lumière allumée), texte et icônes
  #5A4013 sur l'accent ; catégories Éclairage #FFA500, Chauffage #EF6C00, Alarme #C00000.
- Polices : Poppins 400 (libellés) et 600 (titre) à la place de Montserrat ; Manrope 800
  pour la grande valeur du curseur (nouveau widget `value` de la vue).


### Ajouté
- Interrupteur graphique ON/OFF sous le titre pour les lumières (état confirmé, grisé
  pendant l'envoi).
- Curseur rotatif de luminosité (`dimmable: true`) : arc 270°, ±5 %, envoi temporisé
  `light.turn_on brightness_pct`, appui court = allumer/éteindre, appui long = retour.
- Moteur : mode réglage générique (`ItemDelegate::has_control`, `control_*`), `ItemState`
  (texte ou interrupteur), widgets `toggle` et `arc` dans la vue.

### Modifié
- En-tête remonté au milieu de l'espace au-dessus du disque (y = 58), largeur limitée.
- Disque 176 px, titre y = 300, interrupteur y = 372, pagination y = 425.


### Ajouté
- Module `crow_light` : catégorie Éclairage > pièces > lumières, abonnement aux états
  Home Assistant, appui court = `homeassistant.turn_on` / `turn_off` selon l'état confirmé,
  « Envoi… » jusqu'à confirmation (5 s), commandes désactivées si état inconnu,
  indisponible ou Home Assistant déconnecté.
- Moteur : interface `ItemDelegate` pour les modules (couleur, ligne d'état, action),
  ordre des catégories (Éclairage, Chauffage, Alarme), détection de la connexion
  Home Assistant (client avec abonnement aux états), ligne d'état sous le titre.
- Police d'icônes : sélection de 41 icônes courantes (pièces, lampes, modules).

### Modifié
- `demo_menu.yaml` ne contient plus que les entrées provisoires Chauffage et Alarme.

### Corrigé
- Sens de rotation inversé : option `reverse_rotation` (activée pour le CrowPanel 2.1).

### Ajouté
- Moteur de navigation C++ (`components/crow`) : arbre de menus, pile de navigation,
  sélection mémorisée par niveau, appui court (entrer) / long (retour, 600 ms),
  retour accueil après 30 s, extinction du rétroéclairage après 60 s, réveil sans action.
- Schéma YAML `crow` : `encoder`, `button`, `backlight`, `long_press`, `menu_timeout`,
  `screen_timeout`, `view` (widgets LVGL), `items` (menu, icônes `mdi:<nom>`).
- Validation à la compilation des icônes (table MDI 7.4.47) et des glyphes compilés.
- `packages/ui/demo_menu.yaml` : menu de démonstration (provisoire).
- Pagination dynamique : points jusqu'à 9 éléments, compteur `x / n` au-delà.

### Modifié
- Design : icône blanche sur disque plein coloré en dégradé, icône et titre agrandis
  (184 px / 120 px / 46 px), suppression de l'en-tête CROW et du statut de connexion ;
  l'en-tête n'apparaît que dans les sous-niveaux (nom du parent).
- Les scripts et lambdas de navigation YAML sont remplacés par le composant C++.

## 0.1.0-dev - Menu d'accueil

### Corrigé
- Accents français : police Montserrat SemiBold locale (v7.222) avec jeu de glyphes
  explicite (ASCII, lettres accentuées françaises, œ/Œ, °, guillemets).
- Icônes : police Material Design Icons 7.4.47 locale au lieu de la branche `master`
  distante ; points de code vérifiés (ampoule U+F0335, thermomètre U+F050F, bouclier U+F0498).
- Réactivité : écran unique réutilisable, mise à jour ciblée des widgets modifiés,
  textes statiques sans allocation, aucune animation.

### Ajouté
- Mise en page du design system : en-tête, icône sur disque teinté, titre, points de
  pagination, statut réel de connexion à l'API.
- `packages/debug.yaml` (optionnel) : mémoire, temps de boucle, durée des rafraîchissements LVGL.
- `examples/iot-crow-local.yaml` : compilation locale depuis la copie de travail.
- Licences des polices et `assets/fonts/README.md`.

### Modifié
- Les actions de la molette sont rattachées par le package UI (`!extend crow_encoder`) :
  le package matériel ne référence plus l'interface.
