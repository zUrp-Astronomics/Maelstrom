# cam87 v1.0 — analyse du firmware de GRIM et source reconstruit

État : source C reconstruit, compilable avec GCC, **comportement identique au binaire
d'origine en émulation**. Rien n'a encore tourné sur une vraie caméra.

## 1. Ce qu'est le binaire

- `cam87 v1.0.bin` : 6 487 octets, STM32F103C8T6, compilé avec IAR et la bibliothèque
  standard ST (SPL), optimisation faible. Les boucles pixel sont de l'assembleur écrit à la main.
- Horloge : l'entrée OSC_IN reçoit le 12 MHz du FT2232H, PLL ×6 → **72 MHz**.
  Le code d'init est la variante ST « 48 MHz » (prévue pour un quartz 8 MHz) : il ne met
  qu'**un** cycle d'attente flash alors que ST en demande deux au-dessus de 48 MHz.
  Ça marche chez vous depuis deux ans, mais c'est hors spécification.
- Si le 12 MHz est absent au démarrage, le firmware continue sans rien dire sur l'oscillateur
  interne 8 MHz : tous les timings sont alors 9 fois plus lents.

## 2. Brochage (identique sur le schéma GRIM et sur la carte Redux v1.1)

| Broche | Signal | Rôle |
|---|---|---|
| PA0 | WR# | écriture dans la FIFO du FT2232H (un octet par front descendant) |
| PA1, PA2 | CK1, CK2 | AD9826 : échantillonnage référence / signal (CDS) |
| PA3 | ACK | AD9826 : horloge ADC, sélectionne aussi octet haut / bas |
| PA4 | S3 | EL7457 → RG (reset du nœud de sortie) |
| PA5 | S2 | EL7457 → H2 et LH |
| PA6 | S1 | EL7457 → H1 |
| PB0, PB2, PB6, PB7 | F0, F2, F4, F5 | CXD1267 : XV4, XV3, XV1, XV2 |
| PB1, PB5 | F1, F3 | CXD1267 : XSG3, XSG1 (transfert photodiodes → registres) |
| PB8 | F6 | CXD1267 : XSUB (vidage des photodiodes) |
| PB9 | F7 | commutation du 15 V de l'ampli CCD |
| PB10 | PELT | Peltier, actif à l'état haut (opto APV1111 puis MOSFET sur Redux) |
| PB11 | TEMP | DS18B20 (sortie drain ouvert) |
| PB13, PB14, PB15 | CLK, MISO, MOSI | SPI2 esclave, relié au port B du FT2232H ; PB12 (NSS) à la masse |
| PC13, PC14, PC15 | SL, SD, SC | port série de configuration de l'AD9826 |

## 3. Fonctionnement

**Commandes.** Trames SPI de 3 octets : commande, paramètre haut, paramètre bas. La réponse
(16 bits) sort pendant les octets 2 et 3. Le premier octet lance TIM3 ; 0,75 ms plus tard
l'interruption TIM3 remet le compteur d'octets à zéro et exécute la commande. Les trois octets
doivent donc arriver en moins de 0,75 ms.

| Code | cam87 | cam86 (GRIM) |
|---|---|---|
| `1B` | lire une trame (exécuté dans la boucle principale) | idem, exécuté dans l'interruption |
| `2B` | **absent** | shift3 (début de pose) |
| `3B` | shift3 **puis** coupe le 15 V : c'est le début d'une pose longue | coupe le 15 V seulement |
| `4B` `5B` `6B` `8B` | ROI Y début, ROI Y nombre, pose en ms, binning | idem |
| `9B` | cooler on/off, **mémorisé en flash** | idem, non mémorisé, valeur contrôlée |
| `AB` | consigne, en 1/16 °C signé (brut DS18B20), mémorisée | consigne en (°C×10)+1280, bornée |
| `CB` | **absent** | clearframe |
| `DB` | init | init |
| `E0` | **nouveau** : gain AD9826 (registre 3), mémorisé | — (l'AD9826 est piloté par le PC) |
| `E1` | **nouveau** : offset AD9826 (registre 6), mémorisé | — |
| `BF` | température capteur, 1/16 °C | température, autre échelle |
| `BE` | consigne | consigne |
| `BD` | cooler on : renvoie 0 ou 1 | renvoie `AA55` / `55AA` |
| `BC` | **gain AD9826** | puissance cooler |
| `BB` | **offset AD9826** | — (version, dans le firmware axsdenied) |
| `BA` | puissance cooler (voir §4, valeur inversée) | — |

C'est l'origine de l'incompatibilité avec les drivers cam86 : vrai SPI au lieu du bit-bang
scruté par l'ATmega, échelle de température différente, codes `BC`/`BB` réaffectés, réponse
`BD` différente, AD9826 configuré par le microcontrôleur et non plus par le PC, pas de `2B`/`CB`.

**Lecture d'une trame** (`frame()`), très proche de cam86 :

1. pose < 20 ms : clearframe, shift3, attente ; 20 à 500 ms : shift3, attente (pose − 17 ms),
   clearframe ; au-delà : la pose a été lancée par `3B` et c'est le PC qui chronomètre.
2. shift2 (transfert des photodiodes), saut de 10 + ROI lignes, purge du registre horizontal.
3. Par ligne : mise à jour du Peltier, shift, 49 coups d'horloge à vide, 4 pixels convertis sans
   écriture, puis 6 000 pixels × 2 octets (12 000 octets), puis 100 coups à vide.
   En binning : 1 500 pixels, chacun sommant 4 pixels capteur dans le nœud de sortie (3 000 octets).
   Il n'y a **pas** de binning vertical dans le firmware.
4. Avant `frame()`, la boucle principale rallume le 15 V et attend 50 ms.

**Au repos**, un shift vertical est fait 256 fois par seconde pour vider les registres
(cam86 ne le fait pas).

**Réglages persistants** : consigne, cooler on/off, gain, offset sont écrits dans la page flash
`0x08003C00` une seconde au plus après modification. Conséquence : le firmware doit rester sous
15 Ko, sinon il écrase son propre code.

## 4. Refroidissement

- Lecture DS18B20 et régulation une fois par seconde, dans la boucle principale.
- Régulateur **intégral pur** : `U = U − 0,01 × (T − consigne)`, T en 1/16 °C, borné à [−1 ; 255].
- PWM logiciel, période 1 s, 256 pas (TIM4). PELT est haut tant que `compteur > U`.
  **U est donc le temps d'arrêt** : rapport cyclique = (255 − U)/256.
- La « puissance » renvoyée par `BA` est `U` : 0 = pleine puissance, 255 = arrêt.
- `U` démarre à 60, soit **76 % de puissance dès la mise sous tension** si le cooler était
  allumé à l'extinction (l'état est mémorisé).
- Gain très faible : pour 1 °C d'écart, U bouge de 0,16 pas par seconde ; il faut environ
  27 minutes pour parcourir toute la plage. Pas de terme proportionnel.
- Pendant la lecture d'une trame, la régulation est figée (boucle principale bloquée) mais le
  PWM continue, mis à jour au début de chaque ligne. cam86, lui, coupe le Peltier pendant la lecture.
- Aucune vérification de la mesure (pas de CRC, pas de détection de sonde absente).

## 5. Points faibles repérés (pistes pour les effets de trame)

Ce sont des constats de lecture du code ; leur effet réel sur l'image reste à mesurer.

1. **Interruptions non masquées pendant la lecture des pixels.** TIM4 tombe toutes les 3,9 ms
   (environ une ligne sur quatre) et allonge un pixel d'à peu près une microseconde, ce qui
   décale l'échantillonnage CDS de ce pixel. Une commande SPI reçue pendant la lecture fait pareil.
2. **Commutation du Peltier pendant la lecture**, synchronisée sur le début de ligne.
3. **Flash à un seul cycle d'attente à 72 MHz** (§1).
4. Blocage possible : `5B` avec 0 ligne fait lire 2³² lignes ; un 4ᵉ octet SPI avant la fin du
   délai fait boucler l'interruption SPI jusqu'à l'expiration de TIM3.
5. Une commande sans réponse renvoie la réponse de la commande précédente.
6. Les écritures directes sur le port B (DS18B20) ne sont pas protégées contre les interruptions.

## 6. Le source reconstruit

| Fichier | Contenu |
|---|---|
| `cam87.c` | toute la logique, nommée comme dans `cam86.c` de GRIM ; chaque fonction porte l'adresse d'origine |
| `timing.S` | boucles pixel et boucle de délai, recopiées instruction pour instruction |
| `startup.c`, `cam87.ld`, `stm32f103.h`, `Makefile` | démarrage, horloge, édition de liens (GCC, sans bibliothèque ST) |
| `doc/cam87_v1.0_desassemblage.lst` | désassemblage complet du binaire d'origine |
| `verify/` | émulateur et scripts de comparaison, avec leurs journaux |

Compilation : `make` (arm-none-eabi-gcc) → `build/cam87.bin`, 6 200 octets.

Correspondance adresses → fonctions du binaire d'origine :

| Adresse | Fonction | Adresse | Fonction |
|---|---|---|---|
| `0x04C6` | délai reset DS18B20 | `0x0B18` | `frame` |
| `0x04D2` / `0x0530` | `wbyte` / `rbyte` | `0x0C10` | `zad` |
| `0x0596` | `initDS12B20` | `0x0C1A` | `zad2` (ms, avec PWM) |
| `0x05DC` / `0x0608` | conversion / lecture DS18B20 | `0x0C90` | `shift` |
| `0x064C` | `hclock` | `0x0CE0` | `shift2` |
| `0x0670` / `0x06A0` | `pixel_dummy` / `pixel_read` | `0x0D58` | `shift3` |
| `0x06D0` / `0x0710` | idem en binning | `0x0DC0` / `0x0DCC` | `clearline` / `clearframe` |
| `0x074E` | interruption SPI2 | `0x0DE2` | `main` |
| `0x083C` / `0x086C` | interruptions TIM3 / TIM4 | `0x1148`–`0x169E` | bibliothèque flottante IAR |
| `0x0890` | `initCamera` | `0x16A0` | `SystemInit` |
| `0x0954` | sauvegarde flash | `0x09AC` | écriture registre AD9826 |
| `0x0A20` | exécution de commande | `0x00EC`–`0x04C4` | bibliothèque ST (GPIO, RCC, SPI, TIM, FLASH) |

## 7. Vérification

Les deux binaires (origine et recompilé) sont exécutés dans un émulateur Cortex-M3 avec un
modèle minimal des périphériques, sur le même scénario : démarrage, 26 commandes SPI, régulation,
sauvegarde flash, trois trames (pose courte sans binning, pose moyenne avec binning, pose longue
`3B` + `1B`), ré-init. Six configurations (3 températures × flash vierge ou renseignée).

- **494 734 écritures de registres par configuration : séquence et valeurs identiques**, réponses
  SPI identiques, page flash identique.
- Horloges pixel (port A) : même nombre d'instructions entre écritures pour 310 698 écritures
  sur 310 721 ; les 23 autres sont des entrées de boucle.
- Horloges verticales : 1 à 2 instructions d'écart sur 80 (environ 2 %).
- Délais DS18B20 et millisecondes : écart inférieur à 0,2 %.
- La boucle de repos est environ 80 % plus lente (bibliothèque flottante GCC), sans effet sur les signaux.

Limites : l'émulateur compte des instructions, pas des cycles ; les interruptions sont injectées
aux mêmes points logiques dans les deux binaires ; aucun test sur matériel.
