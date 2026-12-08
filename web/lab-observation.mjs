// Descriptive simulator-only comparison. No result is passed back to the controller.
function windowSummary(rows) {
  const rates = rows.map(row => row[6]).filter(Number.isFinite).sort((a, b) => a - b);
  const coverage = rows.length ? rates.length / rows.length : 0;
  const intervals = rows.map(row => row[23]).filter(Number.isFinite).sort((a,b) => a-b);
  if (rows.length < 200 || coverage < .8 || intervals.length < 3)
    return { coverage, rate: null };
  const median = values => (values[Math.floor((values.length - 1) / 2)] + values[Math.floor(values.length / 2)]) / 2;
  const typicalInterval = median(intervals);
  return { coverage, rate: median(rates), intervalMad: median(intervals.map(v => Math.abs(v - typicalInterval)).sort((a,b) => a-b)) };
}

export class LabObservation {
  reference = null;
  state = 'Reference acquiring';
  comparison = 'Near reference · below change threshold';
  candidate = '';
  candidateAt = 0;
  lastChange = null;

  update(rows, collectReference) {
    const recent = windowSummary(rows.slice(-250));
    if (!this.reference && collectReference && recent.rate !== null) this.reference = recent;
    let next = 'Reference acquiring';
    if (!this.reference && !collectReference) next = 'Insufficient reference';
    else if (this.reference) {
      if (recent.rate === null || !Number.isFinite(rows.at(-1)?.[6])) next = 'Unreliable or missing readings';
      else {
        const difference = Math.abs(recent.rate - this.reference.rate);
        if (difference <= 1) next = 'Within individual reference';
        else if (this.lastChange !== null && this.lastChange - difference >= 1)
          next = 'Returning toward reference';
        else next = difference >= 2 ? 'Sustained change' : this.comparison;
        if (next === 'Sustained change') this.lastChange = Math.max(difference, this.lastChange ?? 0);
        if (next === 'Within individual reference') this.lastChange = null;
      }
    }
    const time = rows.at(-1)?.[0] ?? 0;
    if (next !== this.candidate) {
      this.candidate = next;
      this.candidateAt = time;
    }
    if (next.startsWith('Unreliable') || next.startsWith('Insufficient') || time - this.candidateAt >= 5000)
      this.state = next;
    if (recent.rate !== null && Number.isFinite(rows.at(-1)?.[6]) && this.reference &&
        !['Reference acquiring', 'Insufficient reference', 'Unreliable or missing readings'].includes(this.state))
      this.comparison = this.state;
    return { state: this.state, reference: this.reference?.rate, ...recent };
  }
}
