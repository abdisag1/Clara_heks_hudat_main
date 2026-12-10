#include "clara/mainboard/display_pages.h"

#include "clara/fixed_format.h"
#include "clara/progmem.h"

namespace clara {
namespace mainboard {

namespace {

void clearLine(LcdLine line) { line[0] = '\0'; }

/** Pads with spaces to exactly kLcdColumns characters. */
void padLine(LcdLine line) {
  uint8_t length = 0;
  while (length < kLcdColumns && line[length] != '\0') ++length;
  while (length < kLcdColumns) line[length++] = ' ';
  line[kLcdColumns] = '\0';
}

void renderSplash(LcdLine lines[kLcdRows]) {
  appendFlash(lines[0], sizeof(LcdLine), CLARA_F("Clara Begins"));
  appendFlash(lines[1], sizeof(LcdLine), CLARA_F("Add 210g of salt"));
  appendFlash(lines[2], sizeof(LcdLine), CLARA_F("& Add 7L of Water"));
  appendFlash(lines[3], sizeof(LcdLine), CLARA_F("Into The Prod Bottle"));
}

void renderDosingPage(const DisplayModel& m, LcdLine lines[kLcdRows]) {
  if (!m.linkOk) {
    appendFlash(lines[0], sizeof(LcdLine), CLARA_F("Dosing board: NO"));
    appendFlash(lines[1], sizeof(LcdLine), CLARA_F("  COMMUNICATION"));
    appendFlash(lines[2], sizeof(LcdLine), CLARA_F("Check I2C cable"));
    return;
  }
  appendFlash(lines[0], sizeof(LcdLine), CLARA_F("Flow: "));
  appendFixed(lines[0], sizeof(LcdLine), m.flowLpm, 2);
  appendFlash(lines[0], sizeof(LcdLine), CLARA_F(" L/min"));

  if (!m.chemicalAvailable) {
    appendFlash(lines[1], sizeof(LcdLine), CLARA_F("NaClO tank EMPTY"));
  } else {
    // "NaClO.Inj: 22.36 mL" already uses 19 of the 20 columns, so the
    // saturation warning gets its own shorter wording to stay visible.
    appendFlash(lines[1], sizeof(LcdLine), m.pumpSaturated ? CLARA_F("Pump MAX: ") : CLARA_F("NaClO.Inj: "));
    appendFixed(lines[1], sizeof(LcdLine), m.lastDoseMl, 2);
    appendFlash(lines[1], sizeof(LcdLine), CLARA_F(" mL"));
  }

  appendFlash(lines[2], sizeof(LcdLine), CLARA_F("Comm.Flow: "));
  // Fewer decimals as the total grows so the line stays within 20 columns.
  const uint8_t decimals = m.totalWaterM3 < 100.0f ? 2 : (m.totalWaterM3 < 10000.0f ? 1 : 0);
  appendFixed(lines[2], sizeof(LcdLine), m.totalWaterM3, decimals);
  appendFlash(lines[2], sizeof(LcdLine), CLARA_F(" m3"));

  // TC = total chlorine: the dose Clara adds to the water. The free residual
  // chlorine (FRC) is lower: it is measured ~30 min later and depends on the
  // chlorine demand of the water. ("Target Total Chlorine" needs 21+ columns.)
  appendFlash(lines[3], sizeof(LcdLine), CLARA_F("Target TC: "));
  appendFixed(lines[3], sizeof(LcdLine), m.targetFrcMgL, 2);
  // "10.00 mg/L" would need 21 columns: drop the space from 10 mg/L up.
  appendFlash(lines[3], sizeof(LcdLine), m.targetFrcMgL < 9.995f ? CLARA_F(" mg/L") : CLARA_F("mg/L"));
}

/**
 * Second line of the status page when no phase is counting down, chosen from
 * the level sensors in this order:
 *   L3 = 0          -> "NaClO tank Empty"   (dosing tank needs NaClO)
 *   L2 = 1          -> "Enough NaClO"       (storage tank full)
 *   L3 = 1, L2 = 0  -> "Waiting for brine"  (ready for the next batch)
 */
void appendLevelMessage(const DisplayModel& m, LcdLine line) {
  if (!m.level3) {
    appendFlash(line, sizeof(LcdLine), CLARA_F("NaClO tank Empty"));
  } else if (m.level2) {
    appendFlash(line, sizeof(LcdLine), CLARA_F("Enough NaClO"));
  } else {
    appendFlash(line, sizeof(LcdLine), CLARA_F("Waiting for brine"));
  }
}

void renderProcessPage(const DisplayModel& m, LcdLine lines[kLcdRows]) {
  appendFlash(lines[0], sizeof(LcdLine), CLARA_F("State: "));
  appendFlash(lines[0], sizeof(LcdLine), stateName(m.state));

  switch (m.state) {
    case kStateProduction:
    case kStateSettling:
    case kStateTransferring:
      appendFlash(lines[1], sizeof(LcdLine), CLARA_F("Time Left: "));
      appendUInt(lines[1], sizeof(LcdLine), m.remainingMin);
      appendFlash(lines[1], sizeof(LcdLine), CLARA_F(" min"));
      break;
    case kStateWaitingForSpace:
    case kStateStandby:
      appendLevelMessage(m, lines[1]);
      break;
    case kStateTransferFault:
      appendFlash(lines[1], sizeof(LcdLine), CLARA_F("Transfer pump error"));
      break;
  }

  appendFlash(lines[2], sizeof(LcdLine), CLARA_F("Voltage: "));
  appendFixed(lines[2], sizeof(LcdLine), m.voltage, 2);
  appendFlash(lines[2], sizeof(LcdLine), CLARA_F(" V"));

  appendFlash(lines[3], sizeof(LcdLine), CLARA_F("L1: "));
  appendFlash(lines[3], sizeof(LcdLine), m.level1 ? CLARA_F("1") : CLARA_F("0"));
  appendFlash(lines[3], sizeof(LcdLine), CLARA_F(" L2: "));
  appendFlash(lines[3], sizeof(LcdLine), m.level2 ? CLARA_F("1") : CLARA_F("0"));
  appendFlash(lines[3], sizeof(LcdLine), CLARA_F(" L3: "));
  appendFlash(lines[3], sizeof(LcdLine), m.level3 ? CLARA_F("1") : CLARA_F("0"));
}

}  // namespace

void renderPage(const DisplayModel& model, uint8_t page, LcdLine lines[kLcdRows]) {
  for (uint8_t row = 0; row < kLcdRows; ++row) clearLine(lines[row]);

  if (model.splash) {
    renderSplash(lines);
  } else if (page % kPageCount == 0) {
    renderDosingPage(model, lines);
    if (model.state == kStateTransferFault) {
      // Keep the error visible on both alternating pages (replaces the last line).
      clearLine(lines[3]);
      appendFlash(lines[3], sizeof(LcdLine), CLARA_F("Transfer pump error"));
    }
  } else {
    renderProcessPage(model, lines);
  }

  for (uint8_t row = 0; row < kLcdRows; ++row) padLine(lines[row]);
}

}  // namespace mainboard
}  // namespace clara
