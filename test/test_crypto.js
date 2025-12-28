console.log('crypto 모듈 테스트');
const crypto = require('crypto');
const hash = crypto.createHash('md5');
hash.update('hello');
console.log('md5:', hash.digest('hex'));
console.log('UUID:', crypto.randomUUID());
console.log('완료');
