console.log('events 테스트 3');
const events = require('events');
const emitter = events.EventEmitter();
console.log('on 호출 전');
emitter.on('test', function(msg) {
    console.log('수신:', msg);
});
console.log('on 호출 후');
emitter.emit('test', 'hello');
console.log('완료');
