[:gb: English](README.md) · **:fr: Français**

# Machine à états

Le package `tools/design/statemachine` fournit la conception et le support
d'exécution des machines à états de Foundation.

## Composants

- `SmdParser` — lit et valide les fichiers de conception `.smd`.
- `SmdPilotValidator` — vérifie la cohérence des définitions de machine et de pilote.
- `StateMachineCppGenerator` — génère du code C++ basé sur Boost.MSM.
- `StateMachinePlantUmlExporter` — exporte les diagrammes d'états au format PlantUML.
- `FrontEnd` — ordonne les événements, gère les demandes temporelles et expose le journal.
- `StateMachineBase` — types de base communs aux implémentations de machines à états.

Le format actif est `foundation-smd-5`. Son schéma de référence et sa documentation
sont disponibles dans [`../_schemas/README.fr.md`](../_schemas/README.fr.md).

## Interface graphique : `statemachine_designer`

[statemachine_designer](https://github.com/pierre-quelin/statemachine_designer)
est une interface graphique pour éditer et visualiser les conceptions de machines
à états Foundation.

L'application :

- édite les conceptions enregistrées en JSON dans des fichiers `.smd` et conserve
  la mise en page du diagramme et les réglages d'affichage dans les fichiers `.smv`
  correspondants ;
- valide les conceptions avec le schéma Foundation `foundation-smd-5` ;
- importe les diagrammes d'états PlantUML compatibles (`.puml` ou `.plantuml`) ;
- exporte les conceptions au format PlantUML (`.puml`) ou Mermaid (`.mmd`) ;
- exporte le diagramme affiché en PDF, SVG ou PNG, et copie les images du diagramme
  ou le texte Mermaid/PlantUML dans le presse-papiers.

La génération de code C++ est assurée par l'outil Foundation
[`statemachine_gen`](../../../statemachine_gen/) ; elle n'est pas effectuée par
l'éditeur.
