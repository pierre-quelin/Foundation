[:gb: English](README.md) · **:fr: Français**

# Configuration

Le package `tools/design/config` charge et gère la configuration JSON de
Foundation. Ses principaux composants sont `IConfigCenter`, qui possède un
document, et `Node`, une vue sur un nœud de ce document.

## Charger et enregistrer une configuration

`createLocal(path)` charge le JSON depuis un fichier, tandis que
`createLocalFromString(json)` analyse une chaîne JSON. Le centre de configuration
local conserve le document en mémoire ; les modifications peuvent être
enregistrées avec `save(path)`.

```cpp
using namespace tools::design::config;

auto center = createLocal("config.json");
Node root = center->root();
Node device = root.at("Device");
```

`root()` renvoie une vue sur le document du centre, pas une copie indépendante.
Gardez le `ConfigCenterPtr` en vie tant que ses nœuds sont utilisés.
`toJsonString()` renvoie le document courant sous forme de texte JSON. Un JSON
invalide ou une erreur d'ouverture de fichier provoque une exception.

Le registre global facultatif fournit `install(center)`, `current()` et
`reset()`. `ApplicationServices::install` enregistre automatiquement son centre
de configuration ; consultez le [guide de la fabrique](../../factory/_docs/README.fr.md)
pour l'initialisation des services d'application.

## Parcourir et inspecter les nœuds

`Node` est une vue modifiable d'un sous-arbre JSON. `at("A/B")` parcourt un
chemin séparé par des barres obliques ou des points et lève une erreur si un
segment manque. `contains(key)` vérifie la présence d'un membre de l'objet.
`items()` énumère un objet sous forme de paires clé/nœud ; `size()` renvoie la
taille d'un objet ou d'un tableau.

Utilisez `contains` avant `operator[]` lorsqu'une clé peut être absente :

```cpp
if (device.contains("Enabled"))
{
    const bool enabled = device["Enabled"].value<bool>();
}
```

Pour un objet, `operator[]` crée la clé manquante avec une valeur nulle. Il ne
permet donc pas de vérifier la présence d'une clé sans modifier le document.
`toJson()` renvoie une copie profonde du sous-arbre sélectionné.

`value<T>()`, `value_or(...)` et `set_value(...)` permettent respectivement de
lire une valeur typée, de fournir une valeur facultative et de modifier le
document. Les types JSON natifs non couverts par les `ValueTraits` de Foundation
peuvent être lus avec `as<T>()`. Pour les types de paramètres pris en charge,
le comportement des valeurs facultatives et les chaînes de délais, consultez
le [guide de la fabrique](../../factory/_docs/README.fr.md).

## Configuration spécifique à une plateforme

Un objet peut définir des champs communs et une carte `Platform` contenant des
surcharges propres à chaque plateforme :

```json
"Device": {
  "Name": "sensor",
  "Platform": {
    "Local": { "InstanceOf": "driver::LocalDevice" },
    "Remote": { "InstanceOf": "driver::RemoteDevice" }
  }
}
```

`PlatformResolvedNode` sélectionne la branche correspondant au nom de la
plateforme active. Si cette branche est un objet, ses champs remplacent
superficiellement les champs communs ; le membre `Platform` est retiré du
résultat résolu. Une branche qui n'est pas un objet remplace le nœud entier.
Sans membre `Platform`, le nœud d'origine est utilisé. Un nom de plateforme
vide ou une branche sélectionnée absente provoque une erreur.

Les aides de démarrage de la fabrique et de l'EventBus appliquent cette
résolution à partir de `ApplicationServices::platformName`. La syntaxe des
références d'objets et le câblage des dépendances sont documentés séparément dans
le [guide de la fabrique](../../factory/_docs/README.fr.md).

## Validation JSON Schema

`SchemaValidator.{hpp,cpp}` valide les configurations JSON dont la racine est un objet avant toute instanciation par la fabrique, à partir du schéma Draft 2020-12 [`foundation-config.schema.json`](../_schemas/foundation-config.schema.json).

- `createLocal` / `load` et `createLocalFromString` / `parse` (`Config.hpp`) valident automatiquement les racines objets et proposent des surcharges acceptant un schéma personnalisé ainsi qu'une liste blanche `allowedInstanceOf`.
- `SchemaIssue::format()` produit `<fichier>:<pointeur-json>: <message>` (propriétés requises manquantes, erreurs de type, `LogLevel` hors énumération, `InstanceOf` / `Bridged` malformés ou non autorisés).
- Les blocs de surcharge `Platform` ainsi que les sous-arbres `Objects` récursifs sont validés avec les entrées de premier niveau.

## Périmètre actuel

`LocalConfigCenter` est le seul centre de configuration implémenté.
L'en-tête `RemoteConfigCenter` n'est qu'un emplacement réservé ; la configuration
distante n'est pas implémentée.
