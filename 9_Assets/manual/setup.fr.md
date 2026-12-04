---
date: 2026-12-04
statut: provisoire, manuel parodique en attendant le vrai
---

> **⚠ Ce manuel est une parodie provisoire : n'en suivez aucune instruction, surtout pas pour
> flasher le firmware.** Maelstrom n'a pas encore de vrai manuel d'installation. Cette page lui garde
> la place avec un faux manuel, faux de bout en bout et exprès. Le vrai manuel la remplacera. En
> attendant, la seule documentation fiable est celle du dépôt : le
> [README du firmware](../../4_Firmware/README.md) dit comment le compiler et le vérifier.

## La méthode

L'installation de Maelstrom tient en trois temps : 1/ brancher, 2/ flasher, 3/ shooter. Le reste
n'est que littérature, et en voici.

## 1/ Brancher

1. Branchez la caméra. Où ? Quelque part. Les connecteurs le sauront avant vous.
2. Le FT2232H de la carte Logic se présente à l'ordinateur. Répondez-lui « enchanté ».
3. Si l'ordinateur propose de chercher un pilote, laissez-le chercher. Ça l'occupe.

## 2/ Flasher

> **Mise en garde** : flasher un STM32 est une affaire sérieuse. C'est pour cela que cette page ne
> vous dira pas comment faire.

1. Tournez la carte Logic face au nord. Le STM32F103 préfère connaître le nord avant de recevoir un
   firmware.
2. Prononcez à voix haute, distinctement, la formule officielle :

   ```text
   STM32, s'il te plaît, deviens une caméra.
   ```

3. Patientez. La barre de progression est imaginaire, mais elle avance.
4. Le flash est réussi quand vous vous sentez plus léger.

## 3/ Refroidir

1. Mettez le TEC en route en lui parlant du mois de janvier.
2. Réglez la consigne sur « froid de canard ». Les valeurs en degrés viendront avec le vrai manuel.
3. Si de la buée apparaît sur le CCD du Nikon D40, c'est que la caméra est émue. Laissez-lui un
   moment.

## 4/ Shooter

1. Pointez la caméra vers le ciel. Le ciel, c'est en haut.
2. Ouvrez le viewer de cam87, ou un client INDI, ou votre carnet de croquis.
3. Temps de pose : un café. Deux cafés pour les nébuleuses faibles.
4. Le premier dark est noir. C'est normal, c'est même tout le principe.

## En cas de problème

- La caméra ne répond pas : elle boude. Proposez-lui une autre nuit.
- L'image est pleine d'étoiles : félicitations, ce n'est pas un problème.
- Rien ne marche : vous avez suivi ce manuel. Relisez l'avertissement en haut de la page.
