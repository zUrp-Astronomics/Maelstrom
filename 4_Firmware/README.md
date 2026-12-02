Le firmware de la carte logique (STM32F103) et le gabarit MProg de l'EEPROM du FT2232H (`cam87.ept`).

Le code est la reconstruction en C et en assembleur du firmware cam87 v1.0 de GRIM, publié sans source ; `doc/ANALYSE.md` raconte la reconstruction. Il est équivalent au binaire d'origine en séquence et en valeurs des écritures périphériques, pas encore en cycles : les écarts de timing sont connus et seront réglés par mesure.

| Fichier | Contenu |
|---|---|
| `cam87.c`, `timing.S` | la logique, et les boucles pixel et de délai en assembleur |
| `startup.c`, `stm32f103.h`, `cam87.ld`, `Makefile` | démarrage, registres, édition de liens, build GCC |
| `verify/` | `emu.py`, un modèle STM32F103 sous Unicorn ; `compare.py`, la comparaison avec le binaire d'origine ; `timing.py`, le rapport des écarts de cycles |
| `doc/` | `ANALYSE.md`, et le désassemblage du binaire d'origine auquel renvoient les adresses `[0x08000xxx]` de `cam87.c` |
| `cam87 v1.0.bin` | le binaire d'origine de GRIM, la référence de la comparaison : il ne se modifie pas |
| `cam87.ept` | le gabarit MProg de l'EEPROM du FT2232H |

## Compiler

Il faut `arm-none-eabi-gcc` et newlib (sous Debian / Ubuntu : `gcc-arm-none-eabi` et `libnewlib-arm-none-eabi`). Depuis la racine du dépôt :

```sh
make -C 4_Firmware
```

Le binaire sort dans `4_Firmware/build/` (`cam87.bin`, `cam87.elf`, `cam87.map`), qui n'est pas versionné.

## Vérifier

Il faut python3 et les modules `unicorn` et `capstone` (`pip install unicorn capstone`). Depuis la racine du dépôt :

```sh
make -C 4_Firmware && python3 4_Firmware/verify/compare.py
```

`compare.py` joue le même scénario sur `cam87 v1.0.bin` et sur `build/cam87.bin`, quel que soit le répertoire courant, et compare les écritures dans les registres périphériques. Il finit par `RESULT: OK` et le code de sortie 0 si elles sont identiques. `python3 4_Firmware/verify/timing.py` donne le rapport des écarts de cycles : c'est un rapport, pas un test.

## Le binaire de la CI

Le job `CI / firmware` compile et vérifie à chaque push et à chaque pull request, puis dépose `cam87.bin` et `cam87.elf` en artefact du run, sous le nom `cam87-firmware` (onglet Actions de la forge, page du run). Les binaires publiés le sont dans les releases GitHub.
