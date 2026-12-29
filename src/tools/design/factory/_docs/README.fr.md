[:gb: English](README.md) · **:fr: Français**

# Fabrique (`tools::design::factory`)

Instanciation pilotée par la configuration : `InstanceOf` dans le JSON → constructeur
`(const ApplicationServices&, config::Node)`.

**Objectifs de Foundation :** simplifier, normaliser, fiabiliser — **sans gestion spécifique à un type ou à une carte**
lorsqu'un mécanisme générique suffit.

**Conventions :** `const ApplicationServices& app` en premier ; le nœud de configuration est nommé `node`.

**Règles :**

| Règle | Détail |
|------|--------|
| Fabrique unique | `FOUNDATION_FACTORY_REGISTER` → `(const ApplicationServices&, config::Node)` uniquement |
| `IObject` | Chaque classe concrète enregistrée dérive de `factory::IObject` (directement ou via `ObjKit`) ; `create` / `createShared` / `InstanceRegistry` effectuent le recast via `dynamic_cast` depuis cette racine |
| Registre local | `Objects { … }` est toujours **en dernier** dans le composite — définitions instanciables |
| Création | `"Child": "first"` → `createShared<T>` (propriétaire) / `obtain<T>` (consommateur) |
| Création d'une collection `Item` | `"Inputs": [{ "Item": "btnUp" }, …]` → `createSharedFromItemList` / `obtainFromItemList` |
| Création nommée | `createSharedNamed<T>(app, parent, "Name", props)` — crée une instance sous `parent` sans entrée `Objects` dans le fichier |
| Référence externe | `"PCA9539": "IOBoard.PCA9539"` — chemin ciblé ; `obtain` utilise le registre si aucune entrée `Objects` n'existe |
| Paramètre simple | `"btnUp": "true"` — lecture via `node["btnUp"]`, pas par la fabrique |

## Utilisation normale (production)

Le JSON nomme la **classe concrète**. Le code C++ manipule uniquement l'**interface**.

```json
"MyIn": {
  "InstanceOf": "io::in::InByPCA9539",
  "Pin": 3
}
```

```cpp
auto myIn = factory::create<io::in::IIn>(app, center->root()["MyIn"]);
```

| Rôle | Détail |
|------|--------|
| `InstanceOf` | Type effectivement construit (enregistré via `FOUNDATION_FACTORY_REGISTER`) |
| `create<T>` | Type attendu par le code (`T` = interface ou classe de base) |
| `ApplicationServices` | Services partagés (configuration, journalisation) — pas les paramètres d'objet du JSON |

Aucun alias n'est nécessaire pour ce flux.

### Lecture des paramètres simples

Les paramètres simples appartiennent au nœud de l'objet et sont lus directement par son constructeur.
Ce ne sont ni des dépendances de la fabrique ni des instances `IObject` enregistrées.

```json
"Worker": {
  "InstanceOf": "app::Worker",
  "Enabled": true,
  "Retries": 3,
  "Address": 116,
  "Name": "worker",
  "TransferTimeout": "250ms"
}
```

```cpp
const bool enabled = node["Enabled"].value<bool>();
const int retries = node["Retries"].value<int>();
const unsigned address = node["Address"].value<unsigned int>();
const std::string name = node["Name"].value<std::string>();
const util::chrono::Delay timeout =
    node["TransferTimeout"].value<util::chrono::Delay>();
```

Les types directement pris en charge sont notamment `std::string`, `bool`, `int`,
`unsigned int`, `std::uint8_t`, `double` et `util::chrono::Delay`.
Utilisez `value<T>()` lorsque le paramètre est obligatoire. Utilisez
`value_or("Key", defaultValue)` pour un paramètre facultatif :

```cpp
const bool enabled =
    node.value_or("Enabled", true);
const Delay timeout =
    node.value_or("TransferTimeout", 250_ms);
```

Lorsque `Key` est absent, `value_or` retourne `defaultValue` sans modifier le JSON. Une valeur
présente est convertie vers le type C++ demandé. Si son type est incorrect ou ne peut pas être
analysé, la lecture lève une erreur : elle ne se replie pas silencieusement sur la valeur par défaut.

`node.at("A/B")` permet de naviguer vers un descendant et `node["Key"]` accède à un enfant de
l'objet courant. Une valeur peut être modifiée à l'exécution sur le nœud sélectionné avec
`node["Key"].set_value(value)`.

#### Délais

Un délai JSON est une chaîne contenant un entier non signé immédiatement suivi d'une unité prise en charge :

| JSON | Signification |
|------|---------|
| `"250ns"` | 250 nanosecondes |
| `"20us"` | 20 microsecondes |
| `"250ms"` | 250 millisecondes |
| `"5s"` | 5 secondes |
| `"2min"` | 2 minutes |
| `"1h"` | 1 heure |

```json
"TransferTimeout": "250ms",
"PowerReductionDelay": "2s",
"SynchronizeTimeout": "30s"
```

```cpp
using namespace util::chrono::literals;

const Delay timeout =
    node.value_or("TransferTimeout", 250_ms);
const Delay total =
    node.value_or("PowerReductionDelay", 2_s);
const std::chrono::nanoseconds ns =
    timeout.toNanoseconds();
```

Dans le code Foundation, préférez les littéraux `Delay` `250_ms` et `2_s`; les littéraux
`std::chrono` sont acceptés par `Delay`, mais les littéraux Foundation évitent les ambiguïtés.
Les valeurs décimales, les signes, les espaces et les suffixes inconnus ne sont pas acceptés par
`Delay::parse`. Lorsqu'un `Delay` est enregistré avec `Node::set_value`, sa représentation JSON
est normalisée en millisecondes, par exemple `250ms`.

## Modèle `Objects` et câblage (câblage de l'application)

Un composite déclare **ses dépendances configurables** via des listes `Item` et `Objects`.
Pour une instance créée en code sous le nœud courant **sans** définition dans le fichier JSON,
utilisez `createSharedNamed` (par exemple, les puces imposées par une carte).

```json
"IOBoard": {
  "InstanceOf": "driver::board::EsploraBoard",
  "Inputs": [
    { "Item": "btnUp" }
  ],
  "Objects": {
    "btnUp": {
      "InstanceOf": "io::in::InByPCA9539",
      "PCA9539": "IOBoard.PCA9539"
    }
  }
}
```

Les listes `Item` viennent d'abord ; **`Objects` vient toujours en dernier**.

```cpp
_mcp2221 = factory::createSharedNamed<MCP2221>(app, node, "MCP2221");
_pca9539 = factory::createSharedNamed<PCA9539>(
    app, node, "PCA9539", {{"I2CMaster", "MCP2221"}, {"Address", 116}});
factory::createSharedFromItemList<io::in::IIn>(app, node, "Inputs", _inputs);
```

| API | Rôle |
|-----|------|
| `create` / `createUniqueFromItemList` | Instancie un `unique_ptr` — **sans** l'enregistrer |
| `createShared` / `createSharedFromItemList` | Instancie depuis un nœud de configuration et l'**enregistre** sous `config::instancePath` |
| `createSharedNamed` | Instancie sous le nœud courant **sans** entrée `Objects` dans le fichier |
| `obtain` / `obtainFromItemList` | Récupère une instance déjà enregistrée ; `createIfMissing=true` permet sa création à la demande |

Propriétaire → `createShared` / listes pour le câblage de configuration, ou `createSharedNamed` pour une instance
absente du JSON ; consommateurs → `obtain` (références telles que `"IOBoard.PCA9539"` même sans entrée `Objects`).

### `createSharedNamed`

Crée tout objet enregistré dans la fabrique sous un parent, sans entrée `Objects` dans le document :

```cpp
factory::createSharedNamed<T>(app, parent, "Name", props);
```

- enregistre sous `instancePath(parent).Name` (par exemple `IOBoard.MCP2221`) ;
- `props` = champs lus par le constructeur de la fabrique (`Address`, `I2CMaster`, …), **non persistés** dans le JSON ;
- `obtain` résout `"IOBoard.Name"` ou le nom court `"Name"` relatif au parent via le registre, sans entrée `Objects`.

Exemple EsploraBoard (puces imposées par la carte) :

```cpp
_mcp2221 = factory::createSharedNamed<MCP2221>(app, node, "MCP2221");
_pca9539 = factory::createSharedNamed<PCA9539>(
    app, node, "PCA9539", {{"I2CMaster", "MCP2221"}, {"Address", 116}});
```

### Résolution de la configuration

`config::follow(root, node, key)` sur un champ de type chaîne :

- contient `.` → référence externe (`IOBoard.PCA9539`) ; les noms courts masquent `Objects` ;
- sinon → `node.Objects/<name>` (référence locale courte).

`config::resolveNamed(root, node, name)` — clé de liaison **ou** nom d'entrée `Objects` (boucle sur `Item`).

`resolveReference("IOBoard.PCA9633_0")` sans liaison de niveau supérieur : repli automatique vers `Objects` ;
si l'entrée est absente (puce créée via `createSharedNamed`), `obtain` consulte `InstanceRegistry`.

`Objects` est un **mot-clé syntaxique** (conteneur) dans le fichier JSON. `instancePath` supprime uniquement
les segments de conteneur — un objet nommé littéralement `"Objects"` est conservé :

| Concept | Exemple | Utilisation |
|---------|---------|-------|
| Chemin physique `Node.path()` | `IOBoard/Objects/MCP2221` | Navigation JSON (`root.at`) |
| Chemin logique `instancePath` | `IOBoard.MCP2221` | Clé de `InstanceRegistry` |
| Instance nommée `Objects` | physique `IOBoard/Objects/Objects` → logique `IOBoard.Objects` | Nom d'instance conservé |
| Nom court `instanceName` | `MCP2221` | Canal du journal (unique : `MCP2221`, `MCP2221~1`, …) |
| Référence locale à la fabrique | `"MCP2221"` | `obtain` / `createShared` au même niveau |
| Référence externe à la fabrique | `"IOBoard.MCP2221"` | depuis ailleurs |
| Instance dérivée `#bridge` | `IOBoard.btnUp#bridge` | Bus EventBus annexe ; pas un nœud dans l'arbre |

`.` sépare les segments issus du JSON. `#` suffixe une **instance technique** associée à une clé canonique
(jamais produite par `instancePath` à partir du chemin physique).

`factory::createShared` / `createSharedNamed` enregistrent sous `instancePath` ; `factory::obtain` lit ce registre
(et instancie uniquement si `createIfMissing` est actif).

### `Bridged`

Raccourci de configuration : instancie l'objet local **et** un EventBus annexe, sans objet `*Bridge` distinct dans le JSON.

```json
"btnUp": {
  "InstanceOf": "io::in::InByPCA9539",
  "PCA9539": "IOBoard.PCA9539",
  "Bridged": "io::in::InBridge"
}
```

- `InstanceOf` = objet local (enregistré sous `instancePath`, par exemple `IOBoard.btnUp`) ;
- `Bridged` = nom de fabrique du pont (`ILaunchable`) ;
- le pont est enregistré sous `derivedInstanceKey(instancePath, "bridge")` → `IOBoard.btnUp#bridge` ;
- le sujet de bus du Ghost/Bridge utilise la même clé canonique **sans** `#bridge` (`IOBoard.btnUp`) ;
- nécessite que `app.eventBus` soit déjà câblé ; `launch()` du pont est immédiat ;
- `destroyGlobalObjects` efface `#bridge` puis la racine.

Sans `Bridged`, aucun objet annexe n'est créé. Côté Remote, `InstanceOf` pointe vers le Ghost ; aucune clé `Bridged`.

### Hors de la fabrique

- Paramètres (`"btnUp": "true"`) : lecture directe depuis le nœud de configuration ;
- objets d'entrée/sortie instanciés ailleurs (`"unknown": "root.OutUnknown"`) : résolution globale, pas dans le
  composite `Objects`.

## `Registry::addAlias` — stratégie

**Première approche :** la configuration reste **concrète** (`InstanceOf` = implémentation réelle).
Nous n'introduisons pas de noms abstraits dans le JSON (par exemple `"InstanceOf": "io::in::IIn"`).

`addAlias(alias, target)` redirige un nom `InstanceOf` vers un autre nom enregistré dans le
registre. La résolution est chaînée (8 niveaux maximum) dans `Registry::find`.

### Cas retenu : tests et bancs sans matériel

**Problème :** réutiliser le JSON de production (ou une copie fidèle) dans des tests unitaires sans matériel ni pilotes réels.

**Solution :** uniquement dans l'exécutable de test, enregistrer un mock et installer la redirection d'alias
**avant** les appels à `factory::create` :

```cpp
Registry::instance().addAlias("io::in::InByPCA9539", "io::in::test::InMock");
```

Le JSON de production reste inchangé :

```json
"InstanceOf": "io::in::InByPCA9539"
```

Le code applicatif reste inchangé :

```cpp
auto myIn = factory::create<io::in::IIn>(app, node);
```

En production : aucun alias → véritable `InByPCA9539`.
Dans les tests : alias installé (fixture globale ou `main` du test) → `InMock`.

Avantages :

- aucun `#ifdef TEST` dans la logique métier ;
- aucune duplication du JSON avec des valeurs `InstanceOf` différentes ;
- le mock peut exposer des aides de test (`set(value)`, etc.).

Voir `tests/tools/design/factory/factory_test.cpp` — cas
`factory_alias_redirects_prod_json_to_mock`.

## Enregistrement d'une classe

Dans le fichier d'implémentation `.cpp` :

```cpp
FOUNDATION_FACTORY_REGISTER(io::in::InByPCA9539,
                            "io::in::InByPCA9539",
                            io_in_InByPCA9539)

// Production (exemple) — voir EsploraBoard.cpp ; lié via build/generated/FactoryLink.cpp
FOUNDATION_FACTORY_REGISTER(driver::board::EsploraBoard,
                            "driver::board::EsploraBoard",
                            driver_board_EsploraBoard)
```

Placez la macro **hors de tout espace de noms englobant** (sinon MSVC peut créer un espace de noms imbriqué incorrect).

Le `main.cpp` (exemple) appelle `foundationFactoryLinkAll()`, puis `create<EsploraBoard>(app, root["EsploraBoard"])`.

Pour une bibliothèque statique : l'application appelle `foundationFactoryLinkAll()`, qui référence tous les
`touch_*` actifs. CMake génère `build/generated/FactoryLink.cpp` via
`foundation_generate_factory_link()` (`tools/GenerateFactoryLink.cmake`) en analysant
`FOUNDATION_FACTORY_REGISTER` dans `ALL_SRCS`.

CMake : la cible du framework est **`foundation`** (STATIC) ; l'exemple compile `main.cpp` et le fichier généré
`FactoryLink.cpp`. `EXCLUDE_LINK_IDS` dans `CMakeLists.txt` retire les types inutilisés de l'application
(par exemple `tools_os_serport_Serport`). L'option `FOUNDATION_WHOLE_ARCHIVE=ON` lie l'intégralité de l'archive si nécessaire.

- **Type** — classe concrète
- **Name** — chaîne identique à `InstanceOf`
- **LinkId** — identifiant C pour `link::touch_<LinkId>()` : **nom qualifié complet du type, avec `::` remplacé par `_`**
  (par exemple `driver::chip::MCP2221` → `driver_chip_MCP2221`, symbole `touch_driver_chip_MCP2221()`)

## Fichiers

| Fichier | Rôle |
|---------|------|
| `Registry.hpp` | Correspondance nom → `Creator`, alias |
| `Register.hpp` | `FOUNDATION_FACTORY_REGISTER`, `link::touch_*` |
| `Factory.hpp` | `createFromNode`, `create<T>` |
| `Tree.hpp` | `itemNames`, `createSharedFromItemList`, `obtainFromItemList`, `createUniqueFromItemList` |
| `Obtain.hpp` | `obtain`, `create` par nom, `createShared`, `createSharedNamed`, `Bridged` / `#bridge` |
| `config/Reference.hpp` | `follow`, `resolveNamed`, `resolveObject` |
| `ApplicationServices.hpp` | `install` / `current` / `reset`, `LogServicePtr`, `resolveNamed` |
| `LinkAll.hpp` | `foundationFactoryLinkAll()` (impl. application) |
