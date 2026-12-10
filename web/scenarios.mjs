const base = [14, 75, 8, .015, 0, .02, 40, 19, 1, 0, 14, 12, .5, 300000, 0, 0, 1];
const start = 3;
export const scenarios = [
  ['S01', 'Resting baseline, no start', 360, () => ({})],
  ['S02', 'Voluntary follow, 22 breaths/min', 6000, i => ({ 0: 22, 10: 22, 13: 600000,
    9: i === 200 ? start : i > 200 && i % 50 === 0 ? 16 : 0 })],
  ['S03', 'High synthetic HR', 1000, i => ({ 1: 154, 9: i === 250 ? start : 0 })],
  ['S04', 'Non-follower, no comfort', 1200, i => ({ 7: 18, 0: 20, 9: i === 250 ? start : 0 })],
  ['S05', 'Mid-cycle dropout', 1100, i => ({ 7: i >= 704 ? 23 : 19, 9: i === 250 ? start : 0 })],
  ['S06', 'Start with invalid radar', 400, i => ({ 7: 23, 9: i === 1 ? start : 0 })],
  ['S07', 'Stable recovery', 1900, i => ({ 7: i >= 701 && i < 760 ? 23 : 19, 9: i === 250 ? start : 0 })],
  ['S08', 'Alternating quality', 1000, i => ({ 7: i % 2 ? 19 : 23, 9: i === 1 ? start : 0 })],
  ['S09', 'Unknown, then confirmed absence', 950, i => ({ 8: i >= 700 ? 2 : i >= 450 ? 0 : 1, 9: i === 250 ? start : 0 })],
  ['S10', 'Timeout in fallback', 550, i => ({ 7: 23, 13: 30000, 9: i === 1 ? start : 0 })],
  ['S11', 'BLE disconnect and reconnect', 950, i => ({ 7: i >= 400 && i < 550 ? 3 : 19, 9: i === 250 ? start : 0 })],
  ['S12', 'Malformed HRS notifications', 800, i => ({ 7: i > 300 ? 51 : 19, 9: i === 250 ? start : 0 })],
  ['S13', 'Consumer outage and resumable snapshots', 1000, i => ({ 9: i === 250 ? start : i === 802 ? 4 : 0 })],
  ['S14', 'Unverified respiratory phase', 700, i => ({ 7: 27, 9: i === 250 ? start : 0 })],
  ['S15', 'Invalid configured fallback', 400, i => ({ 10: 0, 9: i === 250 ? start : 0 })],
  ['S16', 'Phase inversion, motion and drift', 1100, i => ({ 7: i >= 650 ? 27 : 19, 4: i >= 650 ? .8 : 0,
    5: .09, 9: i === 250 ? start : 0 })],
  ['S17', 'Opt-in 2:3 envelope', 650, i => ({ 16: 0, 12: .4, 9: i === 1 ? start : 0 })],
  ['S18', 'V0 report with missing intervals', 6010, i => ({ 13: 600000, 14: 120000, 15: 120000,
    7: i > 2200 && i < 3100 ? 23 : 19, 9: i === 1 ? start : i > 1200 && i % 90 === 0 ? 16 : 0 })]
];
export function scenarioFrame(index, i) {
  return Object.assign([...base], scenarios[index][3](i));
}

export const scenarioHelp = [
  ['Quiet baseline', 'Watch the simulated readings while the light stays off.'],
  ['Changing pace', 'The simulated person starts at 22 breaths/min. The controller works toward a test endpoint of 12 when conditions are met.'],
  ['Faster heartbeat', 'A high synthetic heart rate does not change the breathing pace.'],
  ['Different rhythm', 'The simulated person keeps their own rhythm and the controller waits.'],
  ['Signal loss', 'Watch the light hold its rhythm when the breathing signal drops out.'],
  ['Start without a reading', 'The explicitly authorized fixed rhythm can guide while the sensor looks for a usable signal.'],
  ['Signal returns', 'Watch fixed blue guidance while the controller checks whether measured breathing and the light line up again.'],
  ['Unsteady signal', 'Measurements come and go. Watch the light hold a fixed rhythm.'],
  ['Person leaves', 'An uncertain reading is different from confirmed absence, which ends the run.'],
  ['Session runs out of time', 'The light goes off at the session limit even while the signal is missing.'],
  ['Wearable disconnects', 'The wearable line stops while radar heart rate remains visible.'],
  ['Wearable sends unusable data', 'The simulated receiver rejects incomplete heart-rate messages.'],
  ['Updates are interrupted', 'Playback includes a stop after an interruption in downstream updates.'],
  ['Cycle position is unverified', 'The estimate cannot authorize synchronized guidance without valid cycle position.'],
  ['Invalid starting pace', 'The controller refuses to start without a valid pace.'],
  ['Movement and signal drift', 'Movement, a changing baseline and reversed cycle position interfere with measurement.'],
  ['Fixed rhythm', 'See a steady light with a longer exhale in this 2:3 test cycle.'],
  ['Report with gaps', 'Save a report to see the baseline, guidance and observation phases with missing readings.']
];

function ramp(time, from, to) {
  const x = Math.max(0, Math.min(1, (time - from) / (to - from)));
  return x * x * (3 - 2 * x);
}
scenarios.push(
  ['S19', 'Baseline, agitation and recovery', 3410, i => {
    const t = i / 10;
    const change = ramp(t, 45, 64) - ramp(t, 83, 123);
    return { 0: 12 + (10 + .12 * Math.sin(t * 1.3)) * change,
      1: 72 + 28 * (ramp(t, 48, 72) - ramp(t, 90, 155)), 7: 18,
      9: i === 1 ? 131 : i === 1910 ? 272 : i === 2550 ? 528 : 0,
      10: 12, 11: 12, 13: 340000, 14: 55000, 15: 45000 };
  }],
  ['S20', 'Elevated without a reference', 2010, i => ({ 0: 22 - 3 * ramp(i / 10, 65, 180),
    1: 102 - 8 * ramp(i / 10, 85, 190), 7: 18, 10: 22, 9: i === 1 ? 3 : 0, 13: 200000 })],
  ['S21', 'Excitement and missing signals', 2110, i => {
    const t = i / 10;
    return { 0: 12 + 9 * (ramp(t, 45, 70) - ramp(t, 105, 165)),
      1: 72 + 30 * (ramp(t, 49, 73) - ramp(t, 111, 182)), 10: 12, 16: 0,
      7: t >= 70 && t < 105 ? 6 : 18, 4: t >= 70 && t < 105 ? .7 : 0,
      9: i === 600 ? 3 : 0, 13: 145000 };
  }],
  ['S22', 'Observe four breaths per minute', 1000, () => ({ 0: 4, 7: 18 })]
);
scenarioHelp[0] = ['Observe only — no light', 'Observing synthetic breathing with the light intentionally off.'];
scenarioHelp.push(
  ['Baseline to recovery', 'Watch a dark baseline, changing readings and an authorized timing experiment.'],
  ['Incomplete recovery', 'Starts elevated without a reference. The participant does not confirm a slower pace.'],
  ['Excitement and signal loss', 'An exciting event can produce similar readings. Movement interrupts the radar estimate and the wearable becomes unavailable.'],
  ['Slow breathing, observation only', 'The model breathes four times per minute (15 s cycles). The estimator needs about a minute to report it, labels it unverified and never guides or accelerates it.']
);

export function scriptedState(index, ms) {
  if (index === 18) return ms < 45000 ? 'Simulated baseline' :
    ms < 83000 ? 'Simulated agitation' : ms < 150000 ? 'Simulated recovery' :
    ms < 295000 ? 'Simulated calm' : 'Simulated autonomous observation';
  if (index === 19) return 'Simulated elevated start · no reference or further comfort confirmation';
  if (index === 20) return ms < 45000 ? 'Simulated baseline' : ms < 110000 ? 'Simulated excitement' : 'Simulated settling';
  return index === 21 ? 'Simulated slow spontaneous breathing' : 'No scripted subjective state';
}
