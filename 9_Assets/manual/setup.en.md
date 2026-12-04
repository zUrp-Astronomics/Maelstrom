---
date: 2026-12-04
status: provisional, a parody manual until the real one
---

> **⚠ This manual is a provisional parody: do not follow any of its instructions, least of all to
> flash the firmware.** Maelstrom does not have a real setup manual yet. This page holds its place
> with a fake one, wrong from start to finish, on purpose. The real manual will replace it. Until
> then, the only reliable documentation is the repository itself: the
> [firmware README](../../4_Firmware/README.md) says how to build and verify it.

## The method

Setting Maelstrom up takes three steps: 1/ plug, 2/ flash, 3/ shoot. The rest is just literature,
and here it is.

## 1/ Plug

1. Plug the camera in. Where? Somewhere. The connectors will know before you do.
2. The FT2232H of the Logic board introduces itself to the computer. Answer "pleased to meet you".
3. If the computer offers to look for a driver, let it look. It keeps it busy.

## 2/ Flash

> **Caution**: flashing an STM32 is serious business. That is why this page will not tell you how
> to do it.

1. Turn the Logic board to face north. The STM32F103 likes to know where north is before it is
   given a firmware.
2. Say the official formula out loud, clearly:

   ```text
   STM32, please, become a camera.
   ```

3. Wait. The progress bar is imaginary, but it is moving.
4. The flash has succeeded when you feel lighter.

## 3/ Cool down

1. Start the TEC by telling it about January.
2. Set the setpoint to "brass monkeys". Values in degrees will come with the real manual.
3. If mist appears on the CCD of the Nikon D40, the camera is moved. Give it a moment.

## 4/ Shoot

1. Point the camera at the sky. The sky is up.
2. Open the cam87 viewer, or an INDI client, or your sketchbook.
3. Exposure time: one coffee. Two coffees for faint nebulae.
4. The first dark frame is black. That is normal; that is the whole point.

## Troubleshooting

- The camera does not answer: it is sulking. Offer it another night.
- The image is full of stars: congratulations, that is not a problem.
- Nothing works: you followed this manual. Read the warning at the top of the page again.
