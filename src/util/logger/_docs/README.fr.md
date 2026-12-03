[:gb: English](README.md) · **:fr: Français**

# Journalisation

Le package `util/logger` fournit le service de journalisation de Foundation et
l'abstraction des canaux de journal autour de `spdlog`.

## Contenu

- `LogService` — possède les sorties configurées et enregistre les canaux nommés.
- `Logger` — écrit les messages dans un canal nommé.
- `LoggerSinks` — aides pour les sorties console, fichier, flux et TCP.
- `ILoggerCtrl` — interface de contrôle distant des journaux.
- `TcpLoggerHub` — expose un flux de traces en direct et des commandes via TCP.

Chaque application possède une instance de `LogService` via
`ApplicationServices::logs`. Les canaux peuvent être configurés indépendamment et
partagent les sorties configurées.

## `logger_client` — interface graphique de journalisation

[logger_client](https://github.com/pierre-quelin/logger_client) est une interface
graphique développée en Python et PySide6 qui affiche et contrôle les journaux des applications
Foundation. Elle se connecte à `TcpLoggerHub` sur deux ports TCP : le port des traces
(par défaut `8023`) et le port suivant pour les commandes (par défaut `8024`).

Le client propose :

- une console de traces en direct qui suit les nouveaux messages lorsque la vue est
  en bas, tout en permettant de parcourir l'historique sans interrompre cette vue ;
- la mise en évidence des niveaux de gravité et des filtres locaux par niveau et par
  module, avec sélection de plusieurs modules et recherche ;
- le réglage à distance du niveau de journalisation de chaque module via le canal
  de commandes.

Le canal de commandes prend en charge `gll` (lire les niveaux), `sll <module> <niveau>`
(régler le niveau d'un module) et `help`. Les réponses se terminent par une ligne
contenant uniquement `.`. Le protocole est décrit dans
[`LoggerProtocol.abnf`](../_Controller/_docs/LoggerProtocol.abnf).

Le protocole TCP n'est ni chiffré ni authentifié ; le serveur logger doit être
exposé uniquement sur un réseau de confiance.
