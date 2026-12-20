[:gb: English](README.md) · **:fr: Français**

# EsploraBoard

Implémentation [`IBoard`](../../io/board/IBoard.h) pour la carte [Arduino Esplora](https://arduino.cc) (retirée du catalogue).

**Objectif PoC :** libusb + interruptions USB HID via **`libesplora_hid`** pour maintenir une faible latence d'entrée. Côté firmware : Arduino-LUFA dans [`Esplora-firmware`](https://github.com).

## Ressources matérielles fixes du PCB

Créées dans le constructeur de la carte (non configurables via les listes `Inputs` / `Item`) :

| Instance | Type | Interface |
|----------|------|-----------|
| `switch1` … `switch4` | `driver::board::EsploraSwitch` | `IIn` |
| `rgbLed` | `driver::board::EsploraRGBLed` | `IRGBWLed` (canal WHITE ignoré / 0) |
| `lightSensor` | `driver::board::EsploraLightSensor` | `IADC` |

Chemins d'accès (`Obtain`) : `EsploraBoard.switch1`, `EsploraBoard.rgbLed`, `EsploraBoard.lightSensor`.

`getOutput` / `getLed` / `getPWM` retournent `nullptr`.

État actuel : **pompe HID** via `libesplora_hid` lorsqu'un périphérique USB correspondant est présent (`init` bascule en dégradé à l'état Ready sans pompe dans le cas contraire). Entrées pilotées par événements (changement d'état des boutons / synchronisation OUT) ; la pompe s'exécute sur un `tools::os::thread::Thread` dédié (`EsploraHid`) en lecture bloquante avec un délai d'expiration à 0 — sans utiliser l'`EventScheduler` partagé. Firmware : [`Esplora-firmware`](https://github.com).

Identifiants USB : **VID `0x1209`** / **PID `0xE5F1`** (identiques au firmware et à `libesplora_hid`).

## Règle udev sous Linux (accès libusb)

Sans règle udev, `countDevices()` peut réussir tandis que `openByIndex` échoue (`Ready without pump`). Installation :

```bash
sudo cp src/driver/board/_EsploraBoard/_linux/99-esplora-hid.rules /etc/udev/rules.d/
sudo udevadm control --reload-rules
sudo udevadm trigger
sudo usermod -aG plugdev "$USER"   # si nécessaire, puis se reconnaitre
```

Débranchez puis rebranchez l'Esplora. Fichier de règle : [`_linux/99-esplora-hid.rules`](_linux/99-esplora-hid.rules).

## Configuration minimale

```json
{
  "GlobalObjects": [
    { "Item": "EsploraBoard" }
  ],
  "EsploraBoard": {
    "InstanceOf": "driver::board::EsploraBoard",
    "LogLevel": "DEBUG"
  }
}
```

## Surcharge des objets (Bridged / Ghost)

La section optionnelle `Objects.<nom>` ne choisit **pas** quelles entrées/sorties existent ; elle surcharge uniquement les propriétés de création après `resolvePlatform` :

- Sans `InstanceOf` → `createSharedNamed<EsploraXxx>` (type C++ fixe) ; `"Bridged"` attache un relais (*sidecar*)
- Avec `InstanceOf` (ex. `io::in::InGhost`) → `createShared` sur le même chemin (Remote)

### Local / Remote (style Sample)

Deux listes `GlobalObjects` spécifiques par plateforme (comme dans Sample) : **Local** démarre la carte physique ; **Remote** démarre uniquement les objets Ghost aux mêmes chemins d'instance.

```json
{
  "GlobalObjects": {
    "Platform": {
      "Local": [
        { "Item": "EsploraBoard" }
      ],
      "Remote": [
        { "Item": "EsploraBoard.switch1" }
      ]
    }
  },
  "EventBus": {
    "InstanceOf": "tools::design::ipc::EventBus",
    "AppName": "EsploraPoC",
    "Platform": {
      "Local": {
        "Broker": "tcp://127.0.0.1:1883"
      },
      "Remote": {
        "Broker": "tcp://127.0.0.1:1883",
        "ExpectedPlatforms": [ "Local" ],
        "SynchronizeTimeout": "30s"
      }
    }
  },
  "EsploraBoard": {
    "Platform": {
      "Local": {
        "InstanceOf": "driver::board::EsploraBoard",
        "LogLevel": "DEBUG"
      }
    },
    "Objects": {
      "switch1": {
        "Platform": {
          "Local": {
            "Bridged": "io::in::InBridge"
          },
          "Remote": {
            "InstanceOf": "io::in::InGhost"
          }
        }
      }
    }
  }
}
```

- `GlobalObjects.Platform.Local` → `EsploraBoard` (`Platform.Local.InstanceOf`)
- `GlobalObjects.Platform.Remote` → `EsploraBoard.switch1` (Ghost), même chemin de bus que le `Bridged` Local
- Sélection de la plateforme via `platformName=Local` / `Remote` dans `main.ini`
- `ClientId` MQTT = `AppName` + `-` + `platformName` lorsqu'il est absent (`Broker` en ligne ou `Transport` imbriqué)
- Configuration de référence (sources uniquement, **non** installée par le CMake de Sample) : dépôt frère Sample `cfg/esplora/` (`main.json` + `local|remote/main.ini`)

## Prochaines étapes

- Axes du joystick, accéléromètre, microphone, curseur linéaire (*slider*), écran TFT (hors du stub actuel)
