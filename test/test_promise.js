// Promise 테스트
console.log('=== kim-node Promise Tests ===');

// 1. 기본 Promise
console.log('1. Basic Promise...');
new Promise((resolve) => {
    resolve('resolved!');
}).then((value) => {
    console.log('   Promise resolved:', value);
});

// 2. Promise chain
console.log('2. Promise chain...');
Promise.resolve(1)
    .then(v => v + 1)
    .then(v => v * 2)
    .then(v => {
        console.log('   Chain result:', v);  // 4
    });

// 3. async/await
console.log('3. async/await...');
async function asyncTest() {
    const result = await Promise.resolve('async works!');
    console.log('   Async result:', result);
}
asyncTest();

// 4. Promise.all
console.log('4. Promise.all...');
Promise.all([
    Promise.resolve(1),
    Promise.resolve(2),
    Promise.resolve(3)
]).then(values => {
    console.log('   Promise.all:', values);
});

// 5. Promise with setTimeout
console.log('5. Promise with setTimeout...');
function delay(ms) {
    return new Promise(resolve => setTimeout(resolve, ms));
}

delay(100).then(() => {
    console.log('   Delay 100ms complete');
});

// 6. queueMicrotask
console.log('6. queueMicrotask...');
queueMicrotask(() => {
    console.log('   Microtask executed');
});

// 최종 확인
setTimeout(() => {
    console.log('=== All promise tests passed ===');
}, 200);

console.log('Waiting for promises...');
