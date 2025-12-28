// fs 모듈 테스트
console.log('=== kim-node fs Module Tests ===');

const fs = require('fs');
const path = require('path');

// 테스트 파일 경로
const testFile = '/tmp/kim-node-test.txt';
const testDir = '/tmp/kim-node-test-dir';

// 1. writeFileSync 테스트
console.log('1. writeFileSync test...');
fs.writeFileSync(testFile, 'Hello from kim-node!\nLine 2\nLine 3');
console.log('   Write OK');

// 2. existsSync 테스트
console.log('2. existsSync test...');
console.log('   Exists:', fs.existsSync(testFile));
console.log('   Not exists:', fs.existsSync('/tmp/not-exist-file-12345'));

// 3. readFileSync 테스트
console.log('3. readFileSync test...');
const content = fs.readFileSync(testFile, 'utf8');
console.log('   Content:', content.split('\n')[0]);

// 4. statSync 테스트
console.log('4. statSync test...');
const stat = fs.statSync(testFile);
console.log('   Size:', stat.size);
console.log('   isFile:', stat.isFile);
console.log('   isDirectory:', stat.isDirectory);

// 5. appendFileSync 테스트
console.log('5. appendFileSync test...');
fs.appendFileSync(testFile, '\nAppended line');
const newContent = fs.readFileSync(testFile, 'utf8');
console.log('   Lines:', newContent.split('\n').length);

// 6. mkdirSync 테스트
console.log('6. mkdirSync test...');
if (fs.existsSync(testDir)) {
    fs.rmdirSync(testDir);
}
fs.mkdirSync(testDir);
console.log('   Dir exists:', fs.existsSync(testDir));

// 7. readdirSync 테스트
console.log('7. readdirSync test...');
fs.writeFileSync(testDir + '/file1.txt', 'test1');
fs.writeFileSync(testDir + '/file2.txt', 'test2');
const files = fs.readdirSync(testDir);
console.log('   Files:', files);

// 8. unlinkSync 테스트
console.log('8. unlinkSync test...');
fs.unlinkSync(testDir + '/file1.txt');
fs.unlinkSync(testDir + '/file2.txt');
console.log('   Files after delete:', fs.readdirSync(testDir));

// 9. rmdirSync 테스트
console.log('9. rmdirSync test...');
fs.rmdirSync(testDir);
console.log('   Dir exists:', fs.existsSync(testDir));

// 정리
fs.unlinkSync(testFile);

console.log('=== All fs tests passed ===');
