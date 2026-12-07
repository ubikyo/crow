# Changelog

## [Unreleased]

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
