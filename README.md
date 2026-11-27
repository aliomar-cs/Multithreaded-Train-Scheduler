# Multithreaded Train Scheduler

## Project Description
A concurrent railway scheduling simulator written in C using POSIX threads (`pthreads` library in C). Each train runs as an independent thread, while a central main thread coordinates access to a single shared track.

The project explores a problem similar to what operating systems do: how to schedule threads safely while having different priority levels, rules, and resource availability.

## Core Features

- Concurrent simulation: One thread per train (up to 65 max), with independent loading and crossing times.
- Thread synchronization: Used a mutex `pthread_mutex_t` and condition variables `pthread_cond_t` for coordination and signaling with the main thread and the train threads.
- Priority selection: Trains are classified as either having high priority if they start with a capital letter or low priority if they start with a lower case letter. Separate waiting queues for high and low priority trains travelling east and west.
- Direction alternation scheduling: After two consecutive crossings in one direction, a waiting train in the opposite direction receives preference if one is available.
- One train at a time track access: The scheduler allows only one train to cross at a time to simulate a realistic problem.
- Timestamped event logging: Tracks when trains become ready, enter the track, and finish crossing.
- Randomized input generator: A Python script generates random train configurations with a specified number of trains to test the scheduler under variety of different scenarios.

## How it works
The simulation consists of a main thread acting as the scheduler and multiple train threads.

1. Read the input: Each row is a train and it describes a train's direction, loading time, and crossing time. Train IDs are assigned based on file order, starting at 0.
2. Start the simulation: The scheduler (main thread) creates a thread for each train and uses a condition variable broadcast all to release them at the simulation start time when all train threads have been made.
3. Load and queue: Each train waits for its loading duration, announces that it is ready, and joins one of four queues based on direction and priority.
4. Select a train: The scheduler evaluates the waiting queues according to the scheduling rules and signals the selected train's condition variable.
5. Cross and release: The selected train occupies the shared track for its crossing duration. Once finished, it updates the track state and wakes the scheduler.
6. Finish: The main thread joins all worker threads and releases synchronization resources.

### Scheduling Rules

The train scheduler follows five rules to determine which train is allowed to cross the track:

1. Track Availability: Only one train can occupy the main track at a time to preventing simultaneous crossings.
2. Train Priority: High priority trains (E, W) are preferred over low priority trains (e, w) while still being checking the rules.
3. Same Priority and Direction: When multiple trains have the same priority and travel in the same direction, the train that finishes loading first is selected. If their loading times are equal, the train with the lower ID is selected for tie-breaker.
4. Same Priority and Opposite Directions: When trains have equal priority but travel in opposite directions, the scheduler prefers the direction opposite to that of the previous crossing. If no train has crossed yet then eastbound trains receive preference.
5. Fairness and Starvation Prevention: After two consecutive trains travel in the same direction, a waiting train traveling in the opposite direction is given the next opportunity to cross if one is available.


## Build and run

Requirements: GCC or any C compiler 

### Clone the repo
```bash
git clone https://github.com/aliomar-cs/Multithreaded-Train-Scheduler.git
cd Multithreaded-Train-Scheduler
```

### Compiling Using Make
Inside the cloned repo
```bash
# Compile the simulator
make mts

# Run an input
./mts tests/input1.txt
```

### Compiling Using GCC
Inside the cloned repo
```bash
# Compile the simulator
gcc mts.c -o mts -pthread

# Run an input
./mts tests/input1.txt
```

### Input format
Each line represents one train:

```text
<direction> <loading_time> <crossing_time>
```

```text
<direction>
```
There are 4 options: 
eEwW

e = Eastbound train low priority
E = Eastbound train high priority
w = Westbound train low priority
W = Westbound train high priority

```text
<loading_time>
```
loading_time Expected time for the train to load to become ready, measured in tenths of a second

```text
<crossing_time>
```
crossing_time Expected time for the train to spend on the track before reaching the other side, measured in tenths of a second

Example:

```text
e 10 6
W 6 7
E 3 10
```

This input has three trains with IDs 0, 1, and 2. Train 2 completes loading first, after 0.3 seconds and spends 1.0 second on the track.

### Example output

```text
00:00:00.3 Train  2 is ready to go East
00:00:00.3 Train  2 is ON the main track going East
00:00:00.6 Train  1 is ready to go West
00:00:01.0 Train  0 is ready to go East
00:00:01.3 Train  2 is OFF the main track after going East
00:00:01.3 Train  1 is ON the main track going West
00:00:02.0 Train  1 is OFF the main track after going West
00:00:02.0 Train  0 is ON the main track going East
00:00:02.6 Train  0 is OFF the main track after going East
```

Timestamps are measured relative to simulation start using a monotonic clock. Minor timing differences may happen and a 0.1 seconds difference is fine due to operating system scheduling.

## Generate random test cases

The included Python script creates random train configurations for a specified number of trains. The output can be copied into a text file or piped into a text file and passed directly to mts:

```bash
python3 tests/testcases_generator.py 10 > random_test.txt
./mts random_test.txt
```

This creates a file with 10 random trains. The generator selects random directions and loading crossing times from 0 to 20 tenths of a second. The script generates testcases to input and it does not provide excepted outputs to compare with the programs output.

## Project structure

```text
Multithreaded-Train-Scheduler/
├── mts.c                       
├── makefile                    
├── README.md                   
└── tests/
    ├── input1.txt              
    ├── ...
    ├── input6.txt
    └── testcases_generator.py  
```

## Implementation notes

Known limitation: When several trains finish loading at the same time. The OS's thread scheduling can affect the order in which they enter the waiting queues. As a result, the main thread may select a lower priority train before a higher priority train as it sees the lower priority train before the higher priority train is enqueued to the waiting queue.

