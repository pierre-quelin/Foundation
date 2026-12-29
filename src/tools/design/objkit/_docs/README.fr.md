[:gb: English](README.md) · **:fr: Français**

# Kit d'objet

`tools/design/objkit` fournit `ObjKit`, une classe de base pour les composants
créés par la fabrique Foundation. Elle regroupe l'accès aux services
`ApplicationServices`, au nœud de configuration, au journal, à l'ordonnanceur
d'événements et à l'interface des machines à états générées.

## Initialisation d'un composant

Faites dériver le composant créé par la fabrique de `ObjKit` et transmettez les
services de l'application et son nœud de configuration au constructeur de base :

```cpp
class MyComponent : public tools::design::objkit::ObjKit
{
public:
    MyComponent(const tools::design::ApplicationServices& app,
                tools::design::config::Node node)
        : ObjKit(app, node)
    {
        needLogger();
        needScheduler();
    }
};
```

`services()` renvoie les services partagés de l'application, `config()` renvoie
le nœud de configuration du composant et `shortName()` renvoie le dernier nom du
chemin de configuration.

## Journalisation

Appelez `needLogger()` pour associer un journal au nom court du composant. La
valeur facultative `LogLevel` de la configuration est appliquée à ce canal.
En cas de collision de noms, `ObjKit` alloue un nom de canal unique. Utilisez
`logger()` après `needLogger()` ; appeler `logger()` avant l'initialisation
provoque une erreur.

## Ordonnanceur d'événements

Appelez `needScheduler()` avant d'utiliser `scheduler()`. Par défaut, `ObjKit`
acquiert un ordonnanceur partagé auprès de `SchedulerService`. Un composant peut
demander un ordonnanceur exclusif avec une priorité, une politique
d'ordonnancement et une affinité CPU explicites. Si sa configuration contient
une entrée de fabrique `EventScheduler`, `ObjKit` utilise cet ordonnanceur.
Un nœud racine `SchedulerPool` facultatif configure la capacité des ordonnanceurs
partagés.

Les deux surcharges de `needScheduler` acceptent une capacité minimale
d'événements en attente. L'initialisation échoue si l'ordonnanceur acquis ne
satisfait pas cette exigence.

Avant de détruire les membres dérivés utilisés par des callbacks en attente,
annulez les temporisateurs et déconnectez les signaux, puis appelez
`drainScheduler()`. Cette méthode attend la fin du travail en file (5 secondes
par défaut) ; en cas d'expiration, elle journalise un avertissement et renvoie
`false`. Le destructeur de base libère le handle de l'ordonnanceur, mais les
destructeurs dérivés doivent effectuer cette attente au bon moment de leur
propre arrêt.

## Machines à états générées

`needStateMachine(machine)` garantit la présence d'un ordonnanceur pour le
composant, crée un `FrontEnd` et construit la machine si le `unique_ptr` fourni
est vide. Après avoir affecté le pointeur vers le pilote, appelez
`startStateMachine(machine)` pour planifier son démarrage sur le thread de
l'ordonnanceur. `frontEnd()` expose l'interface utilisée pour planifier les
événements et gérer les délais.
