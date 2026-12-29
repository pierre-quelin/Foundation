[:gb: English](README.md) · **:fr: Français**

# Foundation

Foundation fournit un framework C++ orienté configuration pour créer des applications.

_"Rendez à César ce qui est à César, et à Jess ce qui est à Dieu"_<br>
_Encore merci aux "Rois du désert" (1999) et à leur Dieu sans qui tout ceci n'existerait pas._

## Avantages

- **Séparation claire :** l’orchestration du framework est distincte des comportements spécialisés.
- **Standardisation et réutilisation :** le framework fournit un socle commun conçu pour répondre aux besoins communs des produits. Les projets le configurent plutôt que de le modifier, ce qui limite les variantes spécifiques et simplifie les évolutions et la maintenance.
- **Architecture extensible :** le code commun peut s’enrichir de nouveaux composants tout en préservant, autant que possible, la configuration des projets existants.

### Points de vigilance

- La configuration influence directement le comportement de l’application : elle doit être validée et les composants instanciables doivent être explicitement autorisés.
- Les erreurs de configuration, les dépendances manquantes ou les incompatibilités peuvent provoquer des échecs à l’exécution.
- Les interactions entre composants, leur cycle de vie et leur compatibilité doivent être documentés et testés.

## Documentation des packages

Foundation est organisée comme une arborescence de packages orientés configuration. Les liens
marqués **Documentation** pointent vers une documentation propre au package.

- [`src/`](src/)
  - **Utilitaires**
    - [`util/chrono`](src/util/chrono/) — délais, dates et horloges
    - [`util/json`](src/util/json/) — prise en charge de JSON
    - [`util/logger`](src/util/logger/) — infrastructure de journalisation
      - [Documentation](src/util/logger/_docs/README.fr.md)
      - [Interface graphique : `logger_client`](https://github.com/pierre-quelin/logger_client)
  - **Services de conception**
    - [`tools/design/config`](src/tools/design/config/) — configuration JSON locale, nœuds et surcharges par plateforme
      - [Documentation](src/tools/design/config/_docs/README.fr.md)
    - [`tools/design/factory`](src/tools/design/factory/) — fabrique pilotée par la configuration et cycle de vie des objets
      - [Documentation](src/tools/design/factory/_docs/README.fr.md)
    - [`tools/design/db`](src/tools/design/db/) — abstractions de base de données et de migration
      - [Documentation](src/tools/design/db/_docs/README.fr.md)
    - [`tools/design/ipc`](src/tools/design/ipc/) — bus d'événements, transports de communication et ponts réseau TLS
    - [`tools/design/objkit`](src/tools/design/objkit/) — services partagés des objets
      - [Documentation](src/tools/design/objkit/_docs/README.fr.md)
    - [`tools/design/resilience`](src/tools/design/resilience/) — reconnexion exponentielle, délais, heartbeats et watchdog
      - [Documentation](src/tools/design/resilience/_docs/README.fr.md)
    - [`tools/design/scheduler`](src/tools/design/scheduler/) — ordonnancement et événements différés
    - [`tools/design/signal`](src/tools/design/signal/) — signaux et slots
    - [`tools/design/statemachine`](src/tools/design/statemachine/) — analyseur de machines à états et génération C++
      - [Documentation](src/tools/design/statemachine/_docs/README.fr.md)
      - [Documentation des schémas](src/tools/design/statemachine/_schemas/README.fr.md)
      - [Interface graphique : `statemachine_designer`](https://github.com/pierre-quelin/statemachine_designer)
    - [`tools/design/time`](src/tools/design/time/) — demandes temporelles et gestionnaires d'horloge
  - **Services système**
    - [`os/env`](src/os/env/) — lecture portable des variables d'environnement
    - [`os/startup`](src/os/startup/) — démarrage et configuration du journal
    - [`os/sync`](src/os/sync/) — mutex et sémaphores
    - [`os/thread`](src/os/thread/) — threads et affinité CPU
    - [`os/timer`](src/os/timer/) — temporisateurs et horloges pilotées
    - [`os/serport`](src/os/serport/) — abstraction du port série et pont EventBus
      - [Documentation](src/os/serport/_docs/README.fr.md)
    - [`os/smartcard`](src/os/smartcard/) — abstraction des lecteurs de cartes à puce (PC/SC) et protocole CCID
      - [Documentation](src/os/smartcard/_docs/README.fr.md)
    - [`os/socket`](src/os/socket/) — sockets TCP et UDP
      - [Documentation](src/os/socket/_docs/README.fr.md)
  - **Protocoles**
    - [`protocol/i2c`](src/protocol/i2c/) — prise en charge du protocole I2C
      - [Documentation](src/protocol/i2c/_docs/README.fr.md)
    - [`protocol/serial`](src/protocol/serial/) — prise en charge des protocoles série
      - [`iso1745`](src/protocol/serial/iso1745/) — protocole de trames série ISO 1745
        - [Documentation](src/protocol/serial/iso1745/_docs/README.fr.md)
    - [`protocol/usb`](src/protocol/usb/) — prise en charge du protocole USB et du transport AOA
  - **Abstraction matérielle**
    - [`io/adc`](src/io/adc/) — entrées analogiques
    - [`io/board`](src/io/board/) — interfaces de cartes
    - [`io/in`](src/io/in/) — entrées numériques
    - [`io/led`](src/io/led/) — interfaces LED
    - [`io/out`](src/io/out/) — sorties numériques
    - [`io/pwm`](src/io/pwm/) — sorties PWM
  - **Actionneurs et capteurs**
    - [`actsens/solenoid`](src/actsens/solenoid/) — actionneurs solénoïdes
  - **Pilotes**
    - [`driver/board`](src/driver/board/) — implémentations de cartes
      - [`EsploraBoard`](src/driver/board/_EsploraBoard/)
        - [Documentation](src/driver/board/_EsploraBoard/_docs/README.fr.md)
    - [`driver/chip`](src/driver/chip/) — implémentations des composants
      - [`MCP2221`](src/driver/chip/_MCP2221/)
        - [Documentation](src/driver/chip/_MCP2221/_docs/README.fr.md)
      - [`PCA9539`](src/driver/chip/_PCA9539/)
        - [Documentation](src/driver/chip/_PCA9539/_docs/README.fr.md)
      - [`PCA9633`](src/driver/chip/_PCA9633/)
        - [Documentation](src/driver/chip/_PCA9633/_docs/README.fr.md)
      - [`PCA9635`](src/driver/chip/_PCA9635/)
        - [Documentation](src/driver/chip/_PCA9635/_docs/README.fr.md)
  - **Outils de développement**
    - [`tools/statemachine_gen`](src/tools/statemachine_gen/) — générateur de code de machines à états
    - [`sample/statemachine`](src/sample/statemachine/) — exemple de machine à états

Lorsqu'un package dispose d'une documentation, celle-ci suit la convention
`_docs/README.md` et `_docs/README.fr.md`. Les schémas de machines à états font exception :
leur documentation se trouve à côté des fichiers de schéma JSON.

## Licence

Ce projet est distribué sous la **GNU Lesser General Public License v3.0** (LGPL-3.0).

Pour consulter le texte complet de la licence, voir : https://www.gnu.org/licenses/lgpl-3.0.txt

Exception : src/tools/design/statemachine/_schemas/foundation-smd-X.schema.json est sous licence MIT. Voir _schemas/LICENSE-MIT. Tous les autres fichiers restent sous LGPL-3.0.

Une licence commerciale alternative (par exemple pour une liaison statique sans obligation de relinking LGPL-3.0) est disponible sur demande auprès du titulaire des droits d'auteur. Les contributions sont acceptées selon les termes de l'[Accord de licence contributeur (CLA)](CLA.md).
