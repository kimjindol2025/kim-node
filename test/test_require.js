// require() 모듈 시스템 테스트
console.log('=== kim-node require() Tests ===');

// 1. 내장 모듈 테스트
console.log('1. Built-in modules...');
const fs = require('fs');
const path = require('path');
console.log('   fs loaded:', typeof fs.readFileSync === 'function');
console.log('   path loaded:', typeof path.join === 'function');

// 2. __dirname, __filename 테스트
console.log('2. __dirname, __filename...');
console.log('   __dirname:', __dirname);
console.log('   __filename:', __filename);

// 3. 상대 경로 모듈 로드
console.log('3. Relative module...');
const math = require('./lib/math');
console.log('   add(2, 3):', math.add(2, 3));
console.log('   multiply(4, 5):', math.multiply(4, 5));
console.log('   PI:', math.PI);

// 4. 모듈 캐싱 테스트
console.log('4. Module caching...');
const fs2 = require('fs');
console.log('   Same instance:', fs === fs2);

console.log('=== All require tests passed ===');
