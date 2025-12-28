// 타이머 테스트
console.log('=== kim-node Timer Tests ===');

let count = 0;

// 1. setTimeout 테스트
console.log('1. setTimeout test (500ms)...');
setTimeout(() => {
    console.log('   setTimeout fired!');
    count++;
}, 500);

// 2. setInterval 테스트 (3회 실행 후 중지)
console.log('2. setInterval test (200ms x 3)...');
let intervalCount = 0;
const intervalId = setInterval(() => {
    intervalCount++;
    console.log('   setInterval #' + intervalCount);

    if (intervalCount >= 3) {
        clearInterval(intervalId);
        console.log('   setInterval stopped');
        count++;
    }
}, 200);

// 3. 중첩 setTimeout
console.log('3. Nested setTimeout test...');
setTimeout(() => {
    console.log('   Outer timeout');
    setTimeout(() => {
        console.log('   Inner timeout');
        count++;
    }, 100);
}, 300);

// 4. clearTimeout 테스트
console.log('4. clearTimeout test...');
const cancelId = setTimeout(() => {
    console.log('   ERROR: This should not fire!');
}, 1000);
clearTimeout(cancelId);
console.log('   Timer cancelled');
count++;

// 5. 즉시 실행 (delay 0)
console.log('5. setTimeout(0) test...');
setTimeout(() => {
    console.log('   Immediate timeout fired');
    count++;
}, 0);

// 최종 확인 (1초 후)
setTimeout(() => {
    console.log('');
    console.log('=== Results ===');
    console.log('Expected: 5, Actual:', count);
    console.log(count === 5 ? 'All timer tests passed!' : 'Some tests failed');
}, 1000);

console.log('Waiting for timers...');
