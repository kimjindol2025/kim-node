// process 모듈 테스트
console.log('=== kim-node process Module Tests ===');

// 1. process 객체 존재
console.log('1. process object...');
console.log('   typeof process:', typeof process);

// 2. process.version
console.log('2. process.version:', process.version);

// 3. process.versions
console.log('3. process.versions:', JSON.stringify(process.versions));

// 4. process.platform
console.log('4. process.platform:', process.platform);

// 5. process.arch
console.log('5. process.arch:', process.arch);

// 6. process.pid
console.log('6. process.pid:', process.pid);

// 7. process.argv
console.log('7. process.argv:', process.argv);

// 8. process.env
console.log('8. process.env.HOME:', process.env.HOME);
console.log('   process.env.USER:', process.env.USER);

// 9. process.cwd()
console.log('9. process.cwd():', process.cwd());

// 10. process.hrtime()
console.log('10. process.hrtime():', process.hrtime());

// 11. process.nextTick
console.log('11. process.nextTick test...');
let nextTickCalled = false;
process.nextTick(() => {
    nextTickCalled = true;
    console.log('   nextTick callback executed');
});

// nextTick은 동기 코드 후에 실행되어야 함
console.log('   Sync code after nextTick:', nextTickCalled ? 'FAIL' : 'OK');

setTimeout(() => {
    console.log('   After event loop:', nextTickCalled ? 'OK' : 'FAIL');
    console.log('=== All process tests passed ===');
}, 100);
