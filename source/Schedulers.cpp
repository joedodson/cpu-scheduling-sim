#include "../headers/Schedulers.h"
#include <cstdlib>
#include <ctime>

Scheduler::Scheduler() {
    next_pcb_index = -1;
    ready_queue = NULL;
    last_pp_scheduled_index = -1;
    srand(time(NULL));
}

//constructor for non-RR algs
Scheduler::Scheduler(DList<PCB> *rq, CPU *cp, int alg){
    ready_queue = rq;
    cpu = cp;
    dispatcher = NULL;
    next_pcb_index = -1;
    algorithm = alg;
    last_pp_scheduled_index = -1;
    srand(time(NULL));
}

//constructor for RR alg
Scheduler::Scheduler(DList<PCB> *rq, CPU *cp, int alg, int tq){
    ready_queue = rq;
    cpu = cp;
    dispatcher = NULL;
    next_pcb_index = -1;
    algorithm = alg;
    timeq = timer = tq;
    last_pp_scheduled_index = -1;
    srand(time(NULL));
}

//dispatcher needed to be set after construction since they mutually include each other
//can only be set once
void Scheduler::setdispatcher(Dispatcher *disp) {
    if(dispatcher == NULL) dispatcher = disp;
}

//dispatcher uses this to determine which process in the queue to grab
int Scheduler::getnext() {
    return next_pcb_index;
}

//switch for the different algorithms
void Scheduler::execute() {
    if(timer > 0) timer -= .5;
    if(ready_queue->size()) {
        switch (algorithm) {
            case 0:
                fcfs();
                break;
            case 1:
                srtf();
                break;
            case 2:
                rr();
                break;
            case 3:
                pp();
                break;
            case 4:
                ppwrr();
                break;
            case 5:
                pr();
                break;
            default:
                break;
        }
    }
}

//simply waits for cpu to go idle and then tells dispatcher to load next in queue
void Scheduler::fcfs() {
    next_pcb_index = 0;
    if(cpu->isidle()) dispatcher->interrupt();
}

//shortest remaining time first
void Scheduler::srtf() {
    float short_time;
    int short_index = -1;

    //if cpu is idle, initialize shortest time to head of queue
    if(!cpu->isidle()) short_time = cpu->getpcb()->time_left;
    else {
        short_time = ready_queue->gethead()->time_left;
        short_index = 0;
    }

    //now search through queue for actual shortest time
    for(int index = 0; index < ready_queue->size(); ++index){
        if(ready_queue->getindex(index)->time_left < short_time){ //less than ensures FCFS is used for tie
            short_index = index;
            short_time = ready_queue->getindex(index)->time_left;
        }
    }

    //-1 means nothing to schedule, only happens if cpu is already working on shortest
    if(short_index >= 0) {
        next_pcb_index = short_index;
        dispatcher->interrupt();
    }
}

//round robin, simply uses timer and interrupts dispatcher when timer is up, schedules next in queue
void Scheduler::rr() {
    if(cpu->isidle() || timer <= 0){
        timer = timeq;
        next_pcb_index = 0;
        dispatcher->interrupt();
    }
}

//preemptive priority
void Scheduler::pp() {
    int low_prio;
    int low_index = -1;

    //if cpu is idle, set next pcb in queue as lowest priority initially
    if(!cpu->isidle()) low_prio = cpu->getpcb()->priority;
    else{
        low_prio = ready_queue->gethead()->priority;
        low_index = 0;
    }

    //search through entire queue for actual lowest priority
    for(int index = 0; index < ready_queue->size(); ++index){
        int temp_prio = ready_queue->getindex(index)->priority;
        if(temp_prio < low_prio){ //less than ensures FCFS is used for ties
            low_prio = temp_prio;
            low_index = index;
        }
    }

    //only -1 if couldn't find a pcb to schedule, happens if cpu is already working on lowest priority
    if(low_index >= 0){
        next_pcb_index = low_index;
        dispatcher->interrupt();
    }
}

void Scheduler::ppwrr() {
    int current_prio = -1; //-1 for no running process
    int current_index = -1; // not used

    // If CPU is not idle, get current priority of the running process
    if (!cpu->isidle()) {
        current_prio = cpu->getpcb()->priority;
    }

    // Find the highest priority process in the ready queue
    int highest_prio_in_queue = -1;
    if (ready_queue->size() > 0) {
        highest_prio_in_queue = ready_queue->gethead()->priority;
        for (int i = 1; i < ready_queue->size(); ++i) {
            if (ready_queue->getindex(i)->priority < highest_prio_in_queue) {
                highest_prio_in_queue = ready_queue->getindex(i)->priority;
            }
        }
    }

    // Determine the overall highest priority( compare both running process and highest processes in the queue )
    int overall_highest_prio = -1;
    if (current_prio != -1 && highest_prio_in_queue != -1) {
        if (current_prio < highest_prio_in_queue) {
            overall_highest_prio = current_prio;
        } else {
            overall_highest_prio = highest_prio_in_queue;
        }
    } else if (current_prio != -1) {
        overall_highest_prio = current_prio;
    } else if (highest_prio_in_queue != -1) {
        overall_highest_prio = highest_prio_in_queue;
    }

    // Case 1: CPU is idle or a higher priority process arrived then CONTEXT SWITCH OUT -> TO THE FRIST PROCESS WITH THE HIGHEST PRIORITY FOUND IN THE READY QUEUE
    if (cpu->isidle() || (overall_highest_prio != -1 && current_prio > overall_highest_prio)) {
        // Find the first process with the overall highest priority
        for (int i = 0; i < ready_queue->size(); ++i) {
            if (ready_queue->getindex(i)->priority == overall_highest_prio) {
                next_pcb_index = i;
                last_pp_scheduled_index = i; // Update last scheduled index
                dispatcher->interrupt();
                timer = timeq; // Reset timer for new process
                return;
            }
        }
    }

    // Case 2: Round Robin for same priority processes
    if (!cpu->isidle() && current_prio == overall_highest_prio) {
        // Check if time quantum has expired
        if (timer <= 0) {
            timer = timeq; // Reset timer
            // Find the next process with the same highest priority in a Round Robin fashion
            int start_index = (last_pp_scheduled_index) % ready_queue->size();
            bool found_next = false;
            for (int i = 0; i < ready_queue->size(); ++i) {
                int index_to_check = (start_index + i) % ready_queue->size();
                if (ready_queue->getindex(index_to_check)->priority == overall_highest_prio) {
                    next_pcb_index = index_to_check;
                    last_pp_scheduled_index = index_to_check;
                    dispatcher->interrupt();
                    found_next = true;
                    return;
                }
            }
            // If no other same-priority process found, continue with current process (no preemption)
            if (!found_next) {
                timer = timeq; // Reset timer if no switch
            }
        }
    }
}

//preemptive random
void Scheduler::pr() {
    if(cpu->isidle() || timer <= 0){
        next_pcb_index = rand() % ready_queue->size();
        timer = timeq;
        dispatcher->interrupt();
    }
}

/*
 *
 * Dispatcher Implementation
 *
 */
Dispatcher::Dispatcher(){
    cpu = NULL;
    scheduler = NULL;
    ready_queue = NULL;
    clock = NULL;
    _interrupt = false;
}

Dispatcher::Dispatcher(CPU *cp, Scheduler *sch, DList<PCB> *rq, Clock *cl) {
    cpu = cp;
    scheduler = sch;
    ready_queue = rq;
    clock = cl;
    _interrupt = false;
};

//function to handle switching out pcbs and storing back into ready queue
PCB* Dispatcher::switchcontext(int index) {
    PCB* old_pcb = cpu->pcb;
    PCB* new_pcb = new PCB(ready_queue->removeindex(scheduler->getnext()));
    cpu->pcb = new_pcb;
    return old_pcb;
}

//executed every clock cycle, only if scheduler interrupts it
void Dispatcher::execute() {
    if(_interrupt) {
        PCB* old_pcb = switchcontext(scheduler->getnext());
        if(old_pcb != NULL){ //only consider it a switch if cpu was still working on process
            old_pcb->num_context++;
            cpu->getpcb()->wait_time += .5;
            clock->step();
            ready_queue->add_end(*old_pcb);
            delete old_pcb;
        }
        _interrupt = false;
    }
}

//routine for scheudler to interrupt it
void Dispatcher::interrupt() {
    _interrupt = true;
}