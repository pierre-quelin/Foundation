[:gb: English](README.md) · **:fr: Français**

# Services de base de données

Le package `tools/design/db` fournit une interface de base de données, une
implémentation SQLite, des aides pour les transactions et des migrations SQL
ordonnées.

## Accès à la base de données

`IDatabase` expose l'ouverture et la fermeture d'une connexion, la préparation
et l'exécution de requêtes SQL, le démarrage de transactions et l'identification
du moteur. L'implémentation concrète actuellement fournie par Foundation est
`SqliteDatabase`.

```json
"Database": {
  "InstanceOf": "tools::design::db::SqliteDatabase",
  "Path": "./data/app.db",
  "MigrationsDir": "./db/migrations",
  "TargetSchemaVersion": 2
}
```

`Path` vaut `:memory:` par défaut. Pour créer et ouvrir la base configurée,
appliquer éventuellement les migrations et l'affecter à
`ApplicationServices::db`, appelez `wireDatabase(app, node)` depuis
`DatabaseBoot.hpp`. Cette aide est optionnelle : l'application choisit quand
l'appeler.

Les requêtes préparées utilisent des index de paramètres commençant à 1 et
prennent en charge `NULL`, les entiers 64 bits, les nombres `double` et le texte.
Les résultats de requête se parcourent vers l'avant ; les colonnes se lisent par
index ou par nom. Il n'existe pas d'API BLOB.

Les transactions sont accessibles via `IDatabase::begin()`.
`ScopedTransaction` annule une transaction encore ouverte à sa destruction,
sauf si `commit()` a été appelé :

```cpp
using namespace tools::design::db;

auto statement = app.db->prepare("INSERT INTO app_item (name) VALUES (?)");
statement->bindText(1, "example");

ScopedTransaction transaction(app.db->begin());
statement->execute();
transaction.commit();
```

Les erreurs de base de données sont signalées par `DbException`.

## Migrations de schéma

`SchemaMigrator` applique dans l'ordre des scripts SQL de mise à niveau contenus
dans un répertoire. Le nom de chaque script commence par un numéro de version,
par exemple `001_create_app_item.sql`. Les versions appliquées sont consignées
dans la table `schema_version`, et chaque script est exécuté dans une transaction.
Les migrations ne vont que vers l'avant ; aucun retour automatique à une version
antérieure n'est pris en charge. Si la version cible est inaccessible,
`DbException` est levée.

`wireDatabase` lance les migrations uniquement si `MigrationsDir` et
`TargetSchemaVersion` sont tous deux présents dans la configuration de la base.

## Périmètre actuel

SQLite est le seul moteur concret actuellement fourni. `IDatabase` et les autres
interfaces permettent d'ajouter d'autres implémentations, mais aucun moteur
PostgreSQL ou MySQL n'est inclus ici. `ISecretProvider` n'est qu'une interface ;
l'implémentation SQLite l'ignore actuellement. L'API ne permet pas de lier ou de
lire des données BLOB.
