[:gb: English](README.md) · **:fr: Français**

# Schémas de conception des machines à états Foundation

| Fichier | Rôle |
|---------|------|
| [`foundation-smd-5.schema.json`](foundation-smd-5.schema.json) | Schéma actif pour les fichiers de conception `$schema: "foundation-smd-5"` |
| [`archive/foundation-smd-4.schema.json`](archive/foundation-smd-4.schema.json) | Schéma SMD4 archivé, conservé à titre historique et non pris en charge |

## Source et licence

Le schéma SMD5 de référence est maintenu dans ce répertoire du dépôt Foundation.
Statemachine Designer en conserve une copie pour valider les conceptions pendant
l'édition; cette copie doit rester synchronisée avec le schéma de Foundation.

Les fichiers de schéma actifs et archivés sont sous licence MIT, conformément à
leur `SPDX-License-Identifier`. Consultez [`LICENSE-MIT`](LICENSE-MIT) pour le
texte complet de la licence. Cette exception s'applique uniquement aux schémas;
le reste de Foundation demeure sous licence GNU LGPL v3.0.

## Notes

- Les fichiers `.smd` utilisent `"$schema": "foundation-smd-5"` comme identifiant de version du format.
- Le champ `$schema` du fichier de schéma identifie le méta-schéma JSON Schema Draft 2020-12.
- La racine du document est un groupe d'états synthétique, et non un état UML. Elle définit `initial` et `states`; chaque état composite désigne son état initial parmi ses enfants directs. Un état feuille ne possède pas de champ `initial`.
- Les régions parallèles ne font pas partie de ce format.
- Le schéma valide la structure et les mots-clés. `SmdParser` vérifie également les règles sémantiques, notamment l'existence des états initiaux et des cibles, l'ordre de la phase `^check` et les timers. Le format SMD4 n'est plus pris en charge.
- Dans Foundation, les transitions d'événements conservent leur ordre dans `events`, suivies des transitions de complétion dans `guards`. Les transitions des états imbriqués ont priorité sur celles des composites, et la première transition correspondante est choisie. Les expressions de garde acceptent `!`, `&&`, `||` et les parenthèses; les prédicats sont appelés de gauche à droite avec le court-circuit standard de C++. Une branche `else` réutilise le résultat de l'évaluation, et l'action d'une garde de complétion s'applique uniquement à sa branche `to`.

## Validation

Depuis la racine du dépôt Foundation, avec le paquet Python `jsonschema` installé :

```bash
python -c "import json,jsonschema; jsonschema.validate(json.load(open('src/sample/statemachine/MyDevice.smd')), json.load(open('src/tools/design/statemachine/_schemas/foundation-smd-5.schema.json')))"
```

Statemachine Designer utilise également le schéma SMD5 pour valider les
conceptions pendant l'édition.
