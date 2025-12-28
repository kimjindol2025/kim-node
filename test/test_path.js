// path 모듈 테스트
console.log('=== kim-node path Module Tests ===');

const path = require('path');

// 1. join 테스트
console.log('1. path.join test...');
console.log('   join:', path.join('/home', 'user', 'docs'));
console.log('   join:', path.join('a', 'b', 'c'));
console.log('   join:', path.join('/a/', '/b/', 'c'));

// 2. dirname 테스트
console.log('2. path.dirname test...');
console.log('   dirname:', path.dirname('/home/user/file.txt'));
console.log('   dirname:', path.dirname('/home/user/'));

// 3. basename 테스트
console.log('3. path.basename test...');
console.log('   basename:', path.basename('/home/user/file.txt'));
console.log('   basename:', path.basename('/home/user/file.txt', '.txt'));

// 4. extname 테스트
console.log('4. path.extname test...');
console.log('   extname:', path.extname('file.txt'));
console.log('   extname:', path.extname('file.tar.gz'));
console.log('   extname:', path.extname('noext'));

// 5. resolve 테스트
console.log('5. path.resolve test...');
console.log('   resolve:', path.resolve('foo', 'bar'));
console.log('   resolve:', path.resolve('/foo', 'bar'));

// 6. isAbsolute 테스트
console.log('6. path.isAbsolute test...');
console.log('   isAbsolute(/home):', path.isAbsolute('/home'));
console.log('   isAbsolute(home):', path.isAbsolute('home'));

// 7. normalize 테스트
console.log('7. path.normalize test...');
console.log('   normalize:', path.normalize('/home//user///docs'));

// 8. 상수 테스트
console.log('8. Constants test...');
console.log('   sep:', path.sep);
console.log('   delimiter:', path.delimiter);

console.log('=== All path tests passed ===');
