console.log('Buffer 테스트');
const buffer = require('buffer');
const buf = buffer.alloc(5, 65);
console.log('alloc:', buf.toString());
console.log('완료');
