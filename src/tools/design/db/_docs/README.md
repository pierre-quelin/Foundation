**:gb: English** · [:fr: Français](README.fr.md)

# Database services

The `tools/design/db` package provides a database interface, an SQLite
implementation, transaction helpers and ordered SQL schema migrations.

## Database access

`IDatabase` exposes opening and closing a connection, preparing and executing
SQL, starting transactions, and reporting the engine name. The concrete
implementation currently provided by Foundation is `SqliteDatabase`.

```json
"Database": {
  "InstanceOf": "tools::design::db::SqliteDatabase",
  "Path": "./data/app.db",
  "MigrationsDir": "./db/migrations",
  "TargetSchemaVersion": 2
}
```

`Path` defaults to `:memory:`. To create and open the configured database,
optionally apply migrations, and assign it to `ApplicationServices::db`, call
`wireDatabase(app, node)` from `DatabaseBoot.hpp`. The helper is opt-in; the
application decides when to call it.

Prepared statements use 1-based parameter indexes and support `NULL`, 64-bit
integers, doubles and text. Query results are forward-only; columns can be read
by index or name. There is no BLOB API.

Transactions are available through `IDatabase::begin()`. `ScopedTransaction`
rolls back an open transaction when it is destroyed unless `commit()` was
called:

```cpp
using namespace tools::design::db;

auto statement = app.db->prepare("INSERT INTO app_item (name) VALUES (?)");
statement->bindText(1, "example");

ScopedTransaction transaction(app.db->begin());
statement->execute();
transaction.commit();
```

Database failures are reported with `DbException`.

## Schema migrations

`SchemaMigrator` applies ordered SQL upgrade scripts from a directory. Script
names start with a numeric version, for example `001_create_app_item.sql`.
Applied versions are recorded in the `schema_version` table, and each script
runs in a transaction. Migrations only move forward; automatic downgrades are
not supported. A target version that cannot be reached raises `DbException`.

`wireDatabase` runs migrations only when both `MigrationsDir` and
`TargetSchemaVersion` are present in the database configuration.

## Current scope

SQLite is the concrete backend currently included. `IDatabase` and the other
interfaces allow additional implementations, but PostgreSQL and MySQL backends
are not included here. `ISecretProvider` is an interface only; the SQLite
implementation currently ignores it. The API does not expose BLOB binding or
retrieval.
