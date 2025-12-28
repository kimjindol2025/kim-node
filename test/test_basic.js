// 기본 테스트
console.log('=== kim-node Basic Tests ===');

// 1. 문자열
console.log('1. String test:', 'hello world');

// 2. 숫자
console.log('2. Number test:', 42, 3.14, -100);

// 3. 불리언
console.log('3. Boolean test:', true, false);

// 4. 연산
console.log('4. Math:', 10 + 20, 100 - 50, 5 * 5, 100 / 4);

// 5. 객체
const obj = { a: 1, b: 'two', c: [1, 2, 3] };
console.log('5. Object:', obj);

// 6. 배열
const arr = [1, 'two', { three: 3 }];
console.log('6. Array:', arr);

// 7. 함수
const add = (a, b) => a + b;
console.log('7. Function result:', add(10, 20));

// 8. 템플릿 리터럴
const name = 'kim-node';
console.log(`8. Template: Hello, ${name}!`);

console.log('=== All basic tests passed ===');
