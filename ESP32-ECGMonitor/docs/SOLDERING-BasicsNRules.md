# Soldering Basics and Rules

[简体中文](./SOLDERING-BasicsNRules.zh-CN.md)

Soldering has not been second nature to me, and I realize that I am probably
not alone among experimenters. Even in engineering courses, soldering and
hardware debugging can receive less attention than the rest of the work.

This became important to the ECG project when the breadboard-based system
became cumbersome to test and move. This guide grew from hands-on experiments
and discussions with Euler, the AI assistant. Mistakes, including a damaged
I2C trace, have been instructive. The goal is to make the next attempt safer
and more repeatable, not to pretend that soldering is effortless.

## Why use protoboard?

Solderless breadboards are convenient for experiments, but their mechanical
contacts and loose wires can be disturbed when a circuit is moved. They can be
made portable with suitable support, but that takes care. Soldered protoboard
can make a more secure intermediate assembly and allows flexible component
placement. A custom PCB may be a later step.

Protoboard has its own costs: soldering and desoldering take practice, and
excessive heat or force can damage pads and traces. Plan the layout first,
keep signal wires reasonably short, and leave enough slack for connections not
to be pulled. Check which holes are connected: this project's protoboard has
groups of connected holes as well as rails.

<img src="../images/solderingitems/web/PCB-protoboards.jpeg" alt="PCBs and protoboards used for the ECG project" width="40%">

## Safety first

- Disconnect USB, batteries, and other power sources before soldering,
  desoldering, or measuring resistance or continuity. Let components cool
  before handling them.
- Use fume extraction that draws soldering fumes away from your breathing zone
  and provides suitable filtration or exhaust. Avoid breathing flux fumes.
- Wear eye protection, especially when clipping leads or removing solder.
  Keep the hot iron in its stand when not in use and away from cables and
  flammable materials. Do not leave it unattended while hot.

  <img src="../images/solderingitems/web/visors-w-magnifying-lens.jpeg" alt="Safety visors with magnifying lenses" width="30%">
- Wash hands after handling solder and before eating or drinking. Leaded
  solder contains toxic lead; follow local rules for handling and disposal.
- Keep ECG electrodes disconnected from people during bench construction
  and debugging. A successful solder joint or I2C scan does not establish
  patient safety.

## Tools and supplies

- Scrap protoboard and a spare header or short piece of insulated wire for
  practice.
- Temperature-controlled soldering iron, stand, and a compatible small
  chisel tip. A roughly 1.25 mm tip is a useful starting point for the
  project's header joints; choose a size that contacts the pad and pin
  without touching neighboring connections.
- Electronics solder, preferably flux-core, and electronics-grade flux
  compatible with the solder. Do not use plumbing or acid flux.

  <img src="../images/solderingitems/web/solder-flux-desolder.jpeg" alt="Solder, flux, and desoldering supplies" width="35%">
- A purpose-made brass tip cleaner or a lightly damp soldering sponge.
- Solder wick for removing excess solder, plus a suitable soldering iron.
- Helping hands or a board holder, good lighting, and magnification if useful.

  <img src="../images/solderingitems/web/work-lectern-4-ft.jpeg" alt="Four-foot work lectern used as a soldering work surface" width="35%">
- Wire cutters, wire strippers, a multimeter, and insulated hookup wire
  (such as 24-26 AWG where appropriate).

  <img src="../images/solderingitems/web/various-tools.jpeg" alt="Wire cutters, strippers, multimeter, and hookup wire" width="35%">
- Heat-shrink tubing sized to the wire and a heat gun if insulation is
  needed. Avoid an open flame near the board.
- Optional reusable mounting putty to hold a wire **away from the hot joint**;
  do not apply the iron to the putty.

## Flux, heat, and solder flow

Flux helps remove surface oxides so solder can wet the metal. Flux-core
solder contains flux already; a small amount of additional electronics flux
can help when reworking a joint or using solder wick. Use enough for the
work, rather than assuming that more is always better. Follow the flux
manufacturer's instructions for cleaning any residue.

Use a clean, lightly tinned tip and good contact with both the pad and the
pin. The aim is to heat the joint enough for solder to flow onto both
surfaces, not to keep heating it indefinitely. Solder can flow into narrow
spaces by capillary action when the surfaces are clean and adequately heated.
If solder will not flow, stop and reassess the tip, cleanliness, flux, and
contact instead of forcing the pad or repeatedly applying heat.

## Practice: one header joint

Practice on scrap before working on the ECG board.

1. With everything unpowered, place a spare header in the protoboard and
   hold it securely. Identify the pad and its neighboring copper connections.
2. Clean and lightly tin the iron tip. Touch the tip to the header pin and
   the surrounding pad so both can warm.
3. Feed a small amount of flux-core solder to the heated joint, not just onto
   the tip. When it flows onto the pad and pin, remove the solder, then the
   iron. Let the joint cool without movement.
4. Inspect under good light and magnification. Look for solder that wets the
   pad and pin without an obvious gap or unintended bridge. A neat shape is
   helpful, but appearance alone cannot prove a sound electrical connection.
5. Once cool, with power still disconnected, check continuity from the header
   to its intended connection and check for unintended shorts to neighboring
   independent connections. Adjacent holes on the same copper strip are
   intentionally connected; consult the layout before interpreting a beep.

If a joint looks wrong, let it cool, add electronics flux as appropriate,
and reheat briefly with good contact. Do not pull on a pin while its solder
is solid. If solder will not flow or a pad starts to lift, stop and inspect.

### Removing excess solder

For a bridge or excess solder, apply appropriate flux if needed and place
solder wick against the joint. Heat the wick with the iron until solder flows
into it; remove the wick and iron together, without dragging or pulling on
the pad. Let the area cool, inspect, and repeat only if needed. Avoid
prolonged or repeated heating, which can damage the board.

## Case study: the SCL pull-up that disappeared

During bring-up, the I2C scan timed out and SCL measured about 0.1 V instead
of near 3.3 V. A lifted eyelet and broken trace were found in the SCL rail,
separating the line from its pull-up. Excessive or repeated heat, poor
wetting, and mechanical force are possible contributors to lifted pads; the
exact cause of this particular damage is not established.

The lesson: a correctly valued resistor cannot pull up a line if the copper
path to it is broken.

<img src="../images/boardtraceproblemandsolution/web/problem-found.jpeg" alt="The damaged SCL trace and lifted eyelet found during I2C debugging" width="45%">

<img src="../images/boardtraceproblemandsolution/web/solution.jpeg" alt="The repaired SCL rail" width="45%">

## Board bring-up checklist

- [ ] With all power disconnected, inspect joints and verify continuity from
      each signal and power connection to its intended destination.
- [ ] Check for unintended shorts between independent rails and neighboring
      pins. Account for intentional connections on protoboard strips.
- [ ] Verify the SCL and SDA pull-ups connect to the respective signal rails
      and to 3.3 V. Breakout-board pull-ups may be in parallel.
- [ ] After powering on, measure VDD, SDA (GPIO8), and SCL (GPIO9) against
      GND. With the bus idle, SDA and SCL should normally be near 3.3 V.
- [ ] Run the I2C scan and compare detected addresses with the devices
      actually installed.

For the detailed procedure, see the
[I2C board bring-up checklist](./I2C-BOARD-BRINGUP.md).

## Further reading

- [Adafruit Guide to Excellent Soldering](https://learn.adafruit.com/adafruit-guide-excellent-soldering)
- [SparkFun: Through-Hole Soldering and Rework](https://learn.sparkfun.com/tutorials/how-to-solder-through-hole-soldering/all)
