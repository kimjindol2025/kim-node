console.log('events 테스트 2');
const events = require('events');
console.log('1. EventEmitter 생성');
const emitter = events.EventEmitter();
console.log('2. 생성 완료');
console.log('3. on 메서드 확인:', typeof emitter.on);
