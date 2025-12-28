console.log('events 테스트 4');
const events = require('events');
const emitter = events.EventEmitter();

// _events 확인
console.log('_events:', emitter._events);

// on 호출
emitter.on('test', function() {
    console.log('호출됨');
});

// _events.test 확인
console.log('_events.test:', emitter._events.test);
console.log('length:', emitter._events.test.length);
console.log('0:', typeof emitter._events.test[0]);

// emit 없이 직접 호출
console.log('직접 호출:');
emitter._events.test[0]();
