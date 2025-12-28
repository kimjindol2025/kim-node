console.log('child_process 테스트');
const cp = require('child_process');
const result = cp.execSync('echo hello');
console.log('결과:', result);
console.log('완료');
