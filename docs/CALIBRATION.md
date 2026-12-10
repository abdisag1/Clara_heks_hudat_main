# Calibration guide

Every tunable value is a **parameter**: it has a name, a unit, an allowed range and a
factory default, and it is stored in EEPROM with a checksum. You change parameters from
a serial terminal (Arduino Serial Monitor, `pio device monitor`, PuTTY, ...) with line
ending **"Newline"**, at **115200 baud for the main board** (setting `report_baud`)
and **9600 baud for the dosing board**.

| Command | Effect |
|---|---|
| `help` (or `cal`) | list the commands |
| `get` | list all parameters: number, name, value, unit, range, description |
| `get <name>` | show one parameter |
| `set <name> <value>` | change a parameter; saved at once, effective at once |
| `set <number> <value>` | same, using the number shown by `get` |
| `defaults` | restore the factory values |
| `status` | live values |

Out-of-range values are rejected with the allowed range, so a typo cannot break the
device.

---

## Dosing board (Arduino Uno, USB port)

### How the dose is calculated

```
flow            Q     = f / flow_k                          (f = flowmeter frequency in Hz)
                Q     = flow_corr_gain * Q + flow_corr_offset   if Q >= flow_corr_min
water per interval  V = integral of Q over dose_interval (20 s)
dose ratio          r = target_frc / naclo_strength          mL NaClO per L water
coefficient         c = coef_low  if Q <= coef_band, else coef_high
NaClO               N = V * r * c                              mL
pump steps          S = N * steps_per_rev / ml_per_rev
```

Example with the defaults at 100 L/min for 20 s: V = 33.3 L, r = 1.5 / 4.5 = 0.333 mL/L,
c = 1.35, N = 15 mL, S = 80 000 steps, spread over the next ~19 s.

### Parameters

| # | Name | Default | Unit | Meaning |
|---|---|---|---|---|
| 0 | `target_frc` | 1.5 | mg/L | total chlorine to add to the water (LCD: "Target TC"). The free residual chlorine measured ~30 min later is lower, by the chlorine demand of the water |
| 1 | `naclo_strength` | 4.5 | g/L | active chlorine in the produced NaClO |
| 2 | `dose_interval` | 20 | s | dosing control period |
| 3 | `steps_per_rev` | 6400 | steps | driver microsteps per pump revolution |
| 4 | `ml_per_rev` | 1.2 | mL | pump output per revolution (set by `pumpcal`) |
| 5 | `flow_k` | 0.5 | Hz/(L/min) | flowmeter constant (set by `flowcal`) |
| 6 | `flow_corr_min` | 5 | L/min | apply the correction above this flow |
| 7 | `flow_corr_gain` | 1.02 | - | Q = gain·Q + offset |
| 8 | `flow_corr_offset` | 8.61 | L/min | Q = gain·Q + offset |
| 9 | `coef_low` | 1.45 | - | dose multiplier at or below `coef_band` |
| 10 | `coef_high` | 1.35 | - | dose multiplier above `coef_band` |
| 11 | `coef_band` | 60 | L/min | flow separating the multipliers |
| 12 | `max_step_rate` | 10000 | steps/s | pump speed limit |
| 13 | `test_step_rate` | 3200 | steps/s | pump speed for `dose` and `pumpcal` |
| 14 | `flow_meter` | 3 | inch | installed meter: 2 = YF-DN50, 3 = YF-DN80, 0 = other (set with `meter`) |

### 0. Select the flowmeter

| Meter | Command | Datasheet | Pulses per litre | Range |
|---|---|---|---|---|
| 2" YF-DN50 | `meter 2` | f = 0.2 × Q (±3 %) | 12 | 10–300 L/min |
| 3" YF-DN80 | `meter 3` | f = 0.5 × Q | 30 | 20–500 L/min |
| 3" meter labelled f = 0.05 × Q | `meter 3 0.05` | f = 0.05 × Q | 3 | 20–500 L/min |

`meter` sets `flow_k` from the datasheet, switches the linear correction off (gain 1,
offset 0) and saves. `meter` without an argument shows the current setting, and
`status` warns when the flow is outside the meter's range. `set flow_meter 2` does
the same as `meter 2`.

**Check the label on the installed meter.** Some SEA listings of the aluminium 3"
DN80 give f = 0.05 × Q, while the YF-DN80 datasheet gives f = 0.5 × Q. A wrong
k-factor doses ten times too much or too little. Confirm with the bucket test
(section 2): 100 L should give about 1200 pulses (2" DN50), 3000 pulses (3" DN80,
0.5 × Q) or 300 pulses (0.05 × Q).

Factory default (unchanged from v2.2): 3" with k = 0.5 and the v2.2 field
correction Q = 1.02 × Q + 8.61 above 5 L/min. Selecting a meter with `meter`
replaces that correction with the linear datasheet relation.

### 1. Pump calibration (do this first, and after changing tubing)

You need a measuring cylinder (at least 25 mL, better 50 mL).

1. Prime the pump so the tube is full of liquid (`dose 5`, repeat until liquid comes out).
2. Put the outlet in the empty measuring cylinder.
3. Type `pumpcal 20`. The pump turns exactly 20 revolutions (~40 s at the test speed).
   Automatic dosing pauses meanwhile.
4. When the console prints `pump run finished`, read the volume, e.g. 24.6 mL.
5. Type `pumpcal done 24.6`. The firmware computes `ml_per_rev = 24.6 / 20 = 1.23` and saves it.
6. Check: `dose 20` must now deliver 20 mL (±2 %).

The pumped volume depends a little on speed and back pressure. For the best accuracy,
calibrate against the real injection point, and set `test_step_rate` close to the
typical operating speed (`status` shows the current step rate).

### 2. Flowmeter calibration ("bucket test", optional)

You need a container of known volume (at least 50 L, the more the better).

1. Let water flow into the container at a normal operating flow rate, and type
   `flowcal start` at the moment you start filling.
2. Type `flowcal done <litres>` when you stop, e.g. `flowcal done 200`.
3. The firmware computes `flow_k = pulses / litres / 60`, saves it and resets the linear
   correction to identity (`flow_corr_gain` 1, `flow_corr_offset` 0), because a
   one-point calibration replaces the old curve.

Use `flowcal cancel` to abandon a test. Repeat if fewer than 100 pulses were counted.

If you prefer to keep a two-point curve (like the factory 1.02·Q + 8.61), determine it
against a reference meter at two flows and set `flow_k`, `flow_corr_gain` and
`flow_corr_offset` by hand.

### 3. Target chlorine

* `set naclo_strength <g/L>`: measure the active chlorine of a fresh batch with a
  test kit and enter it. (It depends on salt amount, production time and electrode
  condition.)
* `set target_frc <mg/L>`: the chlorine to add per litre of water.
* Fine-tune with `coef_low` / `coef_high` until the free residual chlorine measured
  at the end of the network matches your target. These multipliers compensate the
  chlorine demand of the water.

### 4. Verification

* `status`: flow, totals, pump queue and speed. `SATURATED` means the pump cannot keep
  up (raise `max_step_rate` if the pump allows it, or use a bigger pump head).
* `log on`: prints every 20 s decision, e.g.
  `33.35 L @ 100.0 L/min x1.35 -> 15.008 mL = 80044 steps`.
* `flowsim 100`: simulates 100 L/min without water, to check the whole chain on the
  bench (`flowsim off` to end; the main board shows "NOTE flow is simulated").

### 5. Calibrating the dosing board from the main board

Every dosing calibration can also be done from the **main board's** console
(115200 baud): put `dosing` in front of the dosing-board command. The main board
sends it to the dosing board over the I2C link, the dosing board executes it and
saves it in its own EEPROM, and the main board prints the answer. The dosing board's
USB console keeps working exactly as before.

| Main board console | Same as on the dosing board |
|---|---|
| `dosing get` / `dosing get <name\|#>` | `get` / `get <name\|#>` |
| `dosing set <name\|#> <value>` | `set <name\|#> <value>` |
| `dosing defaults` | `defaults` |
| `dosing dose <mL>` / `dosing stop` | `dose <mL>` / `stop` |
| `dosing pumpcal <revs>`, then `dosing pumpcal done <mL>` | `pumpcal ...` |
| `dosing meter` / `dosing meter 2\|3 [k]` / `dosing meter 0` | `meter ...` |
| `dosing flowcal start`, then `dosing flowcal done <L>` / `cancel` | `flowcal ...` |
| `dosing flowsim <L/min>\|off` | `flowsim ...` |

```
> dosing set target_frc 1.8
ok - dosing board saved:  0  target_frc = 1.80 mg/L  [0.10 .. 10.00]  total chlorine to add to the water
> dosing pumpcal 25
dosing pump running - collect the output in a measuring cylinder
dosing pump run finished - measure the volume, then dosing pumpcal done <mL>
> dosing pumpcal done 91.25
ok - ml_per_rev = 3.6500 (saved on the dosing board)
```

* One command runs at a time; a second one while the first is being answered gets
  `busy`. An answer normally arrives within 0.1 to 0.3 s.
* `error - the dosing board did not answer`: check `status` and `i2c`. Both boards
  need firmware v3.1; with an older dosing board the main board says so.
* Because the main-board console is also the line to the remote-monitoring unit, the
  same text commands are what a remote calibration sends: see "Remote commands over
  RS485" in the README for the DE/RE wiring and when the RS485 input is active.

---

## Main board (Arduino Mega, USB port)

The main board's serial port is shared with the RS485 line to the Ecophi unit. Console
output also goes out on RS485; the Ecophi parser ignores it (it never starts with `;`).

| # | Name | Default | Unit | Meaning |
|---|---|---|---|---|
| 0 | `production_min` | 180 | min | electrolysis time per batch |
| 1 | `settling_min` | 5 | min | settling time after electrolysis |
| 2 | `transfer_min` | 10 | min | valve open time to transfer a batch |
| 3 | `polarity_cycles` | 1 | - | reverse electrode polarity every N batches |
| 4 | `report_interval` | 60 | s | Ecophi report period |
| 5 | `level_debounce` | 10 | s | a level sensor must be stable this long |
| 6 | `voltage_ref` | 4.85 | V | ADC reference: measure the Mega's 5 V pin |
| 7 | `voltage_divider` | 22.2 | - | voltage sensor divider ratio |
| 8 | `resume_batch` | 1 | - | 1: continue an interrupted batch after a power cut; 0: always start in standby |
| 9 | `report_baud` | 115200 | baud | serial speed of the Ecophi report **and** the main-board console: 9600, 19200, 38400, 57600 or 115200 |
| 10 | `checkpoint_min` | 30 | min | production progress saved every N min; resume point after a power cut (10–120) |
| 11 | `water_ph` | 7.1 | pH | pH of the treated water measured on the last site visit; sent as `ph` in the report (0–14) |
| 12 | `active_cl` | 0.5 | mg/L | active chlorine measured on the last site visit; sent as `active_cl` in the report (0–10) |
| 13 | `remote_cal` | 1 | - | 1: accept commands from the remote unit over RS485 (needs DE on D2, RE on D5); 0: never listen |
| 14 | `usb_window_min` | 2 | min | after a reset the USB console has the serial input this long (0–60) |
| 15 | `usb_idle_min` | 10 | min | while the USB console is used: back to RS485 after this long without input (1–240) |

**Site-visit water quality:** no pH or chlorine sensor is fitted. On each quarterly
visit, measure the treated water at the outlet (pH and DPD chlorine test) and enter
the results, for example `set water_ph 7.25` and `set active_cl 0.45`. The values are
saved in EEPROM and sent in every report until the next visit.

**Baud rate:** the Ecophi RS485 link and the USB console share the Mega's serial
port, so `set report_baud 9600` switches both at once. Change the Serial Monitor to the
new rate right after the command. The setting is saved; `defaults` returns to 115200.
If you forget the rate, try each standard rate in the Serial Monitor: the start-up
banner shows the current one (`Clara main board v3.0 - type help - 115200 baud`).

**Voltage calibration:** measure the battery with a multimeter, compare with `status`, and
scale `voltage_divider` by (multimeter / displayed).

**Interrupted batches:** production progress is saved at fixed checkpoints, every
`checkpoint_min` minutes (default 30). After a power cut the batch resumes from the last
checkpoint reached. Example, 180 min production: interrupted after 45 min, it resumes at
30 min (150 min left); after 65 min it resumes at 60 min (120 min left); before 30 min it
starts again from 0. Settling and transfer restart from the beginning.

The checkpoints only work with `resume_batch 1`. With `resume_batch 0` no checkpoint is
written (no EEPROM wear) and after a power cut the board always starts in standby; a
full production bottle then starts a new batch from 0.

EEPROM wear: a 180 + 5 + 10 min batch saves 9 times (production start, 30/60/90/120/150
min, settling, transfer, standby), spread over 8 EEPROM slots. Measured in the tests:
12 writes on the busiest byte for 10 batches, so the EEPROM (100 000 cycles) lasts more
than 80 000 batches. That is why `checkpoint_min` cannot be set below 10. To abandon it, type `cancel`: the outputs switch off,
the board goes to standby, and the batch is not resumed at the next power-up. To
switch the resume feature off completely, use `set resume_batch 0`. If the production
bottle still reads full, a new batch starts after `level_debounce` seconds, so empty
or refill the bottle first.

**Transfer pump error:** see [TROUBLESHOOTING.md](TROUBLESHOOTING.md). `clear`
acknowledges it once the pump or valve is fixed.

**Bench tests:** `force production`, `force settling`, `force transfer` and
`force standby` jump directly to a state so you can check each relay. `report` sends an
Ecophi frame immediately.
