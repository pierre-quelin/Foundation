[:gb: English](CONTRIBUTING.md) · **:fr: Français**

# Contribuer à Foundation

Merci pour votre intérêt à contribuer à **Foundation** ! Merci de suivre ces règles afin que chaque évolution s'intègre proprement sous Linux (x86_64 / ARM64) et Windows (MSVC / MinGW64).

## Accord de licence contributeur (CLA)

En soumettant une Pull Request, vous acceptez les termes de l'[Accord de licence contributeur (CLA)](CLA.md), autorisant le mainteneur à distribuer votre contribution sous licence **LGPL-3.0** ainsi que sous des **conditions de licence commerciale alternatives**.

## Prérequis

- **Compilateur C++20 :** Clang 19+ (référence sous Linux et Windows MinGW64 UCRT64), GCC 14+, ou MSVC (Visual Studio 2022/2026).
- **CMake 3.25+** avec Ninja, Make ou MSBuild.
- **Python 3** avec `xmlschema` (`pip install -r tools/requirements.txt` sous Windows, ou `python3-xmlschema` sous Debian).
- **Outils de qualité et documentation (recommandés) :** `clang-format`, `clang-tidy`, `cppcheck`, `doxygen` et `graphviz`.

## Compilation et tests en local

Tous les flux de compilation et de vérification s'appuient sur `CMakePresets.json` et les scripts unifiés (`./Build.sh` sous Linux, `.\Build.ps1` sous Windows).

### Linux (Debian / Ubuntu)
```bash
# Récupérer les dépendances tierces déclarées dans Description.xml
./Build.sh fetch

# Configurer, compiler et installer (Clang Release par défaut)
./Build.sh gen

# Exécuter les tests unitaires
./Build.sh utest

# Lancer l'analyse statique (Cppcheck) et générer la documentation Doxygen
./Build.sh check
./Build.sh doc
```

### Windows (PowerShell)
```powershell
# Récupérer les dépendances tierces
.\Build.ps1 fetch

# Configurer, compiler et installer (preset MSVC ou MinGW64 Clang)
.\Build.ps1 gen
.\Build.ps1 -Preset mingw64-release gen

# Exécuter les tests unitaires, Cppcheck et la documentation Doxygen
.\Build.ps1 utest
.\Build.ps1 check
.\Build.ps1 doc
```

## Style de code et formatage

- Respecter les règles définies dans `.clang-format` et `.clang-tidy`.
- Exécuter `clang-format` avant toute soumission :
  - **Linux :** `./tools/ClangFormat.sh` (simulation) / `./tools/ClangFormat.sh -i` (application en place)
  - **Windows :** `.\tools\ClangFormat.ps1` (simulation) / `.\tools\ClangFormat.ps1 -InPlace` (application en place)
- Les avertissements du compilateur sont traités comme des erreurs (`-Wall -Wextra -Werror` sous Clang/GCC, `/W4 /WX` sous MSVC). Tout nouveau code doit compiler avec **zéro avertissement**.

## Vérifications qualité et concurrence

- **Tests unitaires :** Ajouter ou mettre à jour des cas de test Boost.Test dans `tests/` pour toute nouvelle fonctionnalité ou correction. Conserver les assertions Boost.Test (`BOOST_TEST`, `BOOST_REQUIRE`, etc.) sur le thread principal du test.
- **Sanitizers :** Lors de modifications touchant la gestion mémoire, les temporisateurs, les sockets ou le code multithread, valider les changements avec les presets dédiés :
  ```bash
  cmake --preset linux-gcc-asan-ubsan && cmake --build --preset linux-gcc-asan-ubsan --parallel
  ctest --preset linux-gcc-asan-ubsan --output-on-failure

  cmake --preset linux-gcc-tsan && cmake --build --preset linux-gcc-tsan --parallel
  ctest --preset linux-gcc-tsan --output-on-failure
  ```
- **Analyse statique :** S'assurer que `./Build.sh check` / `.\Build.ps1 check` rapporte **0 erreur** et **0 avertissement de performance**.

## Processus de Pull Request

1. Créer une branche dédiée depuis `main` (ex. `feat/...`, `fix/...`, `docs/...`).
2. Rédiger des messages de commit clairs et ciblés (format Conventional Commits : `feat(ipc): ...`, `fix(timer): ...`, `docs(readme): ...`).
3. Vérifier que tous les checks GitHub Actions sont au vert (Debian Trixie Clang/GCC, ASan+UBSan, TSan, cross-compilation ARM64, Windows MinGW64 et Windows MSVC).
4. Référencer les issues associées dans la description de la PR avec `Closes #<numéro>`.
