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
