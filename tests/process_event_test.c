#include <process_internal.h>
#include <assert.h>
#include <stdio.h>
int main(void) {
    struct process_manager s={0};assert(process_core_init(&s) && process_core_add_idle(&s));
    int a=thread_core_create(&s,"event-a"),b=thread_core_create(&s,"event-b");assert(a>0 && b>0);
    assert(!process_core_block(&s,PROCESS_BLOCK_EVENT,0,0));
    assert(process_core_block(&s,PROCESS_BLOCK_EVENT,123,0));assert(process_core_pick(&s,0)==a);
    assert(process_core_block(&s,PROCESS_BLOCK_EVENT,456,0));assert(process_core_pick(&s,0)==b);
    assert(process_core_block(&s,PROCESS_BLOCK_EVENT,123,0));assert(process_core_pick(&s,0)==1);
    process_core_tick(&s,100000);assert(s.tasks[0].info.state==PROCESS_BLOCKED && !s.ready_count);
    process_core_event_wake(&s,999);assert(!s.ready_count);
    process_core_event_wake(&s,123);assert(s.ready_count==2 && s.tasks[a].info.state==PROCESS_BLOCKED);
    process_core_event_wake(&s,123);assert(s.ready_count==2);
    process_core_event_wake(&s,456);assert(s.ready_count==3 && process_core_queue_valid(&s));
    s.tasks[1].info.state=PROCESS_READY;int next=process_core_pick(&s,100000);assert(next==0);
    assert(process_core_block(&s,PROCESS_BLOCK_EVENT,123,100000));assert(process_core_pick(&s,100000)==b);
    assert(process_core_block(&s,PROCESS_BLOCK_EVENT,123,100000));assert(process_core_pick(&s,100000)==a);
    uint64_t tid=s.tasks[b].info.tid;assert(thread_core_finish(&s,tid,-9));
    process_core_event_wake(&s,123);assert(s.tasks[b].info.state==PROCESS_TERMINATED && process_core_queue_valid(&s));
    struct process_manager timed={0};assert(process_core_init(&timed) && process_core_add_idle(&timed));
    int worker=thread_core_create(&timed,"timer");assert(worker>0);
    assert(!process_core_event_block(&timed,42,0,(uint64_t)INT64_MAX+1));
    assert(process_core_event_block(&timed,42,UINT64_MAX-2,5));assert(process_core_pick(&timed,UINT64_MAX-2)==worker);
    process_core_tick(&timed,1);assert(timed.tasks[0].info.state==PROCESS_BLOCKED);
    process_core_tick(&timed,2);assert(timed.tasks[0].info.state==PROCESS_READY && process_core_queue_valid(&timed));
    timed.tasks[worker].info.state=PROCESS_READY;assert(process_core_pick(&timed,2)==0);
    assert(process_core_block(&timed,PROCESS_BLOCK_EVENT,43,2));assert(process_core_pick(&timed,2)==worker);
    process_core_tick(&timed,1000);assert(timed.tasks[0].info.state==PROCESS_BLOCKED);process_core_event_wake(&timed,43);
    assert(timed.tasks[0].info.state==PROCESS_READY && process_core_queue_valid(&timed));
    puts("OK: event waiters, selective broadcast, deadline/wraparound, cleared stale timeout, no polling, queue invariants and terminated waiter.");
}
