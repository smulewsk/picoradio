# picoradio TOSLINK board

A small board (24 × 20.7 mm) for the radio's **optical output**: a Cliff **FCR684205T** TOSLINK transmitter, its 100 nF bypass capacitor and a 3-pin goldpin header. Four M3 holes in the corners. The front of the transmitter is flush with the board edge, so the optical port sticks out 2.3 mm and can go through the case.

<img src="docs/pcb-top.png" alt="TOSLINK board, top side" width="360">

## Connection

| J1 pin | Signal | To the radio |
|---|---|---|
| 1 (square) | **DATA** | GP21 (EXP header on the breakout board) |
| 2 | **3V3** | 3V3 (PWR header) |
| 3 | **GND** | GND (PWR header) |

Turn the optical output on under *Settings → Audio* on the radio's web page (see the main README, *Optical output*).

## Parts

| Ref | Part | Notes |
|---|---|---|
| U1 | Cliff FCR684205T (TME, DigiKey...) | 2.7–5.5 V, 16 Mbps; pin 1 GND, 2 Vcc, 3 Vin |
| C1 | 100 nF X7R, 0805 | the datasheet asks for 0.1 µF within 7 mm of the pins; here 5 mm |
| J1 | goldpin header 1x3, 2.54 mm | straight or angled |

The footprint follows the datasheet (v2.1, 2023-07-11), page 7 *PCB Layout*:
- **Signal pins:** 3 pins 2.54 mm apart, in 0.9 mm holes (the datasheet gives 0.8 mm; 0.9 mm leaves room for the plating tolerance).
- **Mounting legs:** 3 legs in 2.1 mm plated holes (Ø2.0 +0.1 in the datasheet). Two at the rear, 9.2 mm apart, 2.1 mm behind the pins; one at the front, 3.9 mm in front of them.
- **Soldering:** solder the legs too, so the jack holds when the cable is plugged in.

## Board

- **Layers:** 2 layers, 1.6 mm thick, as the datasheet requires.
- **Ground:** a GND pour on both sides, with thermal spokes on the GND pins.
- **Tracks:** 0.5 mm.
- **Gerbers:** ready for JLCPCB in `gerbers/picoradio-toslink-rev1.0-gerbers-jlcpcb.zip` (2 layers, 1.6 mm, HASL). They were checked by reading them back (`generator/check_gerbers_tx.py`):
  - every plated hole has copper on both layers;
  - no shorts;
  - the GND pins are joined on each layer;
  - no silkscreen on pads or outside the board.
- **Revision:** printed from the title block (`${REVISION}`), now Rev 1.0.

## Files

| File | |
|---|---|
| `picoradio-toslink.kicad_pro` / `.kicad_sch` / `.kicad_pcb` | KiCad 8 project; press **B** in the PCB editor to fill the GND pours |
| `picoradio.pretty/` | footprints: `Cliff_FCR684205T`, `PinHeader_1x03_P2.54mm_Row` |
| `picoradio.kicad_sym` | symbol `FCR684205T` |
| `gerbers/` | Gerber + drill zip for JLCPCB |
| `generator/` | the Python scripts that made the board: `tx_geom.py` (all dimensions), `tx_board.py`, `gerbers_tx.py`, and the checks |

## License

Like everything in `hardware/`: [CC BY-NC-SA 4.0](../LICENSE), non-commercial.
