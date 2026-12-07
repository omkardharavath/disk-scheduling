const fs = require('fs');
const path = require('path');

const html = fs.readFileSync(path.join(__dirname, 'index.html'), 'utf8');
const engineSource = html.split('<script id="scheduler-engine">')[1].split('</script>')[0];
const simulate = new Function(engineSource + '\nreturn simulate;')();

const requests = [{ block: 1592, arrival: 0 }];
for (let index = 0; index < 40; index++) {
  requests.push({
    block: (50 + index % 5) * 8 + index % 8,
    arrival: index * 3,
  });
}

const columns = [
  'threshold_ms', 'policy', 'distant_wait_ms', 'avg_wait_ms', 'max_wait_ms',
  'p95_response_ms', 'throughput_req_s', 'overdue', 'head_movement',
];
console.log(columns.join(','));

const thresholds = [25, 50, 75, 100, 125, 150, 200, 500];
const policies = [6, 7];

for (const deadline of thresholds) {
  const config = { head: 53, up: true, rpm: 7200, seek: 1, deadline };

  for (const policy of policies) {
    const result = simulate(requests, config, policy);
    const distantRequest = result.events.find(event => event.id === 0);
    const row = [
      deadline,
      result.name,
      distantRequest.wait,
      result.avgWait,
      result.maxWait,
      result.p95,
      result.throughput,
      result.misses,
      result.movement,
    ];
    console.log(row.map(value => typeof value === 'number' ? value.toFixed(3) : value).join(','));
  }
}
