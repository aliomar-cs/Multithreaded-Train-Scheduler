#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include <time.h>

// Max number of trains allowed in the input
#define NUM_TRAINS 65

pthread_mutex_t mutex;

// Notifies all trains that simulation started
pthread_cond_t start_cond;

// Scheduler waits for a train to wake it up
pthread_cond_t scheduler_cond;

// Each train has its own crossing condition variable
pthread_cond_t train_cond[NUM_TRAINS];

// Permission flags for individual trains
int permission[NUM_TRAINS] = {0};

int start_flag = 0;
struct timespec simulation_start;

typedef struct{
    int id;
    char direction;
    int loading_time;
    int crossing_time;
} Train;

typedef struct{
    // The queue line starts at array index 0 and store the trains id
    int train_ids[NUM_TRAINS];
    int count;
} TrainQueue;

// The train queues
TrainQueue east_high;
TrainQueue east_low;
TrainQueue west_high;
TrainQueue west_low;

// Track and scheduler trackers
int track_busy = 0;
char last_direction = '\0';
int same_direction_count = 0;
int trains_finished = 0;

// Function Prototypes
void enqueue(TrainQueue *queue, int train_id);
void add_to_queue(Train *train);
TrainQueue *get_train_queue(Train *train);
int best_in_queue(TrainQueue *queue, Train train_infos[]);
void dequeue(TrainQueue *queue, int train_id);
int select_next_train(Train train_infos[], char last_direction, int same_direction_count);
void track_scheduler(Train train_infos[], int train_count);
void print_timestamp(void);
void *train_thread(void *t);

int main(int argc, char *argv[]){
    // Check whether the user provided an input filename
    if(argc != 2){
        printf("Error: Please enter the input file name. Ex: ./mts input.txt\n");
        return 1;
    }
    
    pthread_t train_threads[NUM_TRAINS];
    Train train_infos[NUM_TRAINS];
    int train_count = 0;

    // Open the input file
    FILE *file = fopen(argv[1], "r");

    if(file == NULL){
        printf("Error opening input file\n");
        return 1;
    }

    // Read train information
    while(train_count < NUM_TRAINS && fscanf(file, " %c %d %d", &train_infos[train_count].direction, &train_infos[train_count].loading_time, &train_infos[train_count].crossing_time) == 3){
        // Train IDs are assigned in input-file order
        train_infos[train_count].id = train_count;
        train_count++;
    }

    // Close the file
    fclose(file);

    // Initalize multithreading variables
    pthread_mutex_init(&mutex, NULL);
    pthread_cond_init(&start_cond, NULL);
    pthread_cond_init(&scheduler_cond, NULL);

    // Initalize condition variable for all the trains
    for(int i = 0; i < train_count; i++){
        pthread_cond_init(&train_cond[i], NULL);
    }

    // Initalize queue counts to 0 as there are no trains in the queues
    east_high.count = 0;
    east_low.count = 0;
    west_high.count = 0;
    west_low.count = 0;

    // Create the train threads
    for(int i = 0; i < train_count; i++){
        pthread_create(&train_threads[i], NULL, train_thread, &train_infos[i]);
    }

    // Makes all the threads wait untill all threads have been made then the main thread starts the simulation
    pthread_mutex_lock(&mutex);
    clock_gettime(CLOCK_MONOTONIC, &simulation_start);
    start_flag = 1;
    pthread_cond_broadcast(&start_cond);
    pthread_mutex_unlock(&mutex);

    // Main thread schedules the trains
    track_scheduler(train_infos, train_count);

    // Wait for all train threads to finish
    for(int i = 0; i < train_count; i++){
        pthread_join(train_threads[i], NULL);
    }

    // Destroy each train's condition variable
    for(int i = 0; i < train_count; i++){
        pthread_cond_destroy(&train_cond[i]);
    }

    // Destroy the scheduler's condition variable
    pthread_cond_destroy(&scheduler_cond);

    // Destroy the mutex and starting condition variable
    pthread_mutex_destroy(&mutex);
    pthread_cond_destroy(&start_cond);

    return 0;
}

// Add a train to the end of the given queue
void enqueue(TrainQueue* queue, int train_id){
    queue->train_ids[queue->count] = train_id;
    queue->count++;
}

// Add a train to the appropriate queue based on its direction and priority
void add_to_queue(Train *train){
    // Uppercase directions represent high priority trains and Lowercase directions represent low priority trains
    if(train->direction == 'E'){
        enqueue(&east_high, train->id);
    } else if(train->direction == 'W'){
        enqueue(&west_high, train->id);
    } else if(train->direction == 'e'){
        enqueue(&east_low, train->id);
    } else{
        enqueue(&west_low, train->id);
    }
}

// Return the queue based on the train's direction and priority
TrainQueue *get_train_queue(Train *train){
    if(train->direction == 'E'){
        return &east_high;
    } else if(train->direction == 'W'){
        return &west_high;
    } else if(train->direction == 'e'){
        return &east_low;
    } else {
        return &west_low;
    }
}

// Find the best train in a queue based on loading time and train ID
int best_in_queue(TrainQueue *queue, Train train_infos[]){
    // Return -1 if the queue is empty
    if(queue->count == 0){
        return -1;
    }

    int best = queue->train_ids[0];

    // Compare the trains in the queue with the first train
    for(int i = 1; i < queue->count; i++){
        int current = queue->train_ids[i];

        // Choose the train with the shortest loading time
        if(train_infos[current].loading_time < train_infos[best].loading_time){
            best = current;
        } 
        // If loading times are equal choose the train with the smaller ID
        else if(train_infos[current].loading_time == train_infos[best].loading_time && current < best){
            best = current;
        }
    }

    return best;
}

// Remove a specific train from the queue
void dequeue(TrainQueue *queue, int train_id){
    // Search the queue for the train ID
    for(int i = 0; i < queue->count; i++){
        if(queue->train_ids[i] == train_id){
            // Shift the remaining trains one position to the left
            for(int j = i; j < queue->count - 1; j++){
                queue->train_ids[j] = queue->train_ids[j + 1];
            }
            queue->count--;
            return;
        }
    }
}

// Select the next train to cross based on rules
int select_next_train(Train train_infos[], char last_direction, int same_direction_count){
    // Find the best waiting train in each of the four queues
    int eh = best_in_queue(&east_high, train_infos);
    int el = best_in_queue(&east_low, train_infos);
    int wh = best_in_queue(&west_high, train_infos);
    int wl = best_in_queue(&west_low, train_infos);

    // Prevent starvation after two or more consecutive trains travel in the same direction
    if(same_direction_count >= 2){
        if(last_direction == 'E'){
            if(wh != -1){
                return wh;
            } 
            if(wl != -1){
                return wl;
            } 
        }
        else if(last_direction == 'W'){
            if(eh != -1){
                return eh;
            } 
            if(el != -1){
                return el;
            } 
        }
    }

    // Give high priority trains preference
    if(eh != -1 || wh != -1){
        if(eh == -1){
            return wh;
        }
        if(wh == -1){
            return eh;
        } 

        // Both directions have high priority trains
        if(last_direction == 'E'){
            return wh;
        }
        // Choose East if the last train went West or no train has crossed yet
        return eh;
    }

    // Choose a low priority train as there are no high priority ones at the moment
    if(el != -1 || wl != -1){
        if(el == -1){
            return wl;
        } 
        if(wl == -1){
            return el;
        } 

        // Both directions have low priority trains
        if(last_direction == 'E'){
            return wl;
        } 
        // Choose East if the last train went West or no train has crossed yet
        return el;
    }

    // No loaded trains waiting
    return -1;
}

// Schedule trains until all trains have finished crossing
void track_scheduler(Train train_infos[], int train_count){
    // Lock the mutex to protect scheduling variables and queues
    pthread_mutex_lock(&mutex);

    while(trains_finished < train_count){

        // Wait if another train is crossing
        while(track_busy == 1){
            pthread_cond_wait(&scheduler_cond, &mutex);
        }

        // Stop scheduling if every train has finished crossing
        if(trains_finished == train_count){
            break;
        }
        
        // Select the best waiting train
        int next_train = select_next_train(train_infos, last_direction, same_direction_count);

        // No train is currently ready
        if(next_train == -1){
            pthread_cond_wait(&scheduler_cond, &mutex);
            continue;
        }

        // Reserve the track
        track_busy = 1;

        // Remove the selected train from its waiting queue
        dequeue(get_train_queue(&train_infos[next_train]), next_train);

        // Give the selected train permission to cross
        permission[next_train] = 1;

        // Signal the selected train to wake up
        pthread_cond_signal(&train_cond[next_train]);

    }

    pthread_mutex_unlock(&mutex);
}

// Print the time elapsed since the simulation started in HH:MM:SS.tenth format
void print_timestamp(){
    // Get the current time using a monotonic clock
    struct timespec current_time;
    clock_gettime(CLOCK_MONOTONIC, &current_time);

    // Calculate the elapsed time in seconds
    double elapsed = (current_time.tv_sec - simulation_start.tv_sec) + (current_time.tv_nsec - simulation_start.tv_nsec) / 1000000000.0;

    // Round elapsed time to the nearest tenth of a second
    int total_tenths = elapsed * 10.0 + 0.5;

    // Convert to hours, minutes, seconds, and tenths (Hours excluded as the assignment times out after 1 min)
    int hours = 0;
    int minutes = (total_tenths / 600) % 60;
    int seconds = (total_tenths / 10) % 60;
    int tenths = total_tenths % 10;

    printf("%02d:%02d:%02d.%d ", hours, minutes, seconds, tenths);
}

// Simulate the train thread function
void* train_thread(void *t){	
	Train *train = (Train*) t;
    char* train_direction;
    
    // Wait for the main thread to start the simulation
	pthread_mutex_lock(&mutex);
	while(start_flag == 0){
		pthread_cond_wait(&start_cond, &mutex);
	}
	pthread_mutex_unlock(&mutex);

    // Determine the train's direction for printing
    if(train->direction == 'E' || train->direction == 'e'){
        train_direction = "East";
    } else{
        train_direction = "West";
    }

    // Thread simulates loading time FORMULA: loading_time * 100,000 to convert units into microsecond for usleep
    usleep(train->loading_time * 100000);

    // Lock the mutex before accessing the waiting queues
    pthread_mutex_lock(&mutex);

    print_timestamp();
    printf("Train %2d is ready to go %4s\n", train->id, train_direction);

    // Add the loaded train to its waiting queue
    add_to_queue(train);

    // Notify main that a new train is ready
    pthread_cond_signal(&scheduler_cond);

    // Wait until main grants this train permission
    while(permission[train->id] == 0){
        pthread_cond_wait(&train_cond[train->id], &mutex);
    }

    // Scheduler has granted permission to cross
    print_timestamp();
    printf("Train %2d is ON the main track going %4s\n", train->id, train_direction);

    pthread_mutex_unlock(&mutex);

    // Simulate crossing without holding the mutex
    usleep(train->crossing_time * 100000);

    pthread_mutex_lock(&mutex);

    // Train has finished crossing
    print_timestamp();
    printf("Train %2d is OFF the main track after going %4s\n", train->id, train_direction);

    // Determine the direction for scheduling history
    char current_direction;

    if(train->direction == 'E' || train->direction == 'e'){
        current_direction = 'E';
    } else {
        current_direction = 'W';
    }

    // Update consecutive direction tracking
    if(current_direction == last_direction){
        same_direction_count++;
    } else {
        last_direction = current_direction;
        same_direction_count = 1;
    }

    // Release the track and mark this train as finished
    track_busy = 0;
    trains_finished++;

    // Notify main that the track is available
    pthread_cond_signal(&scheduler_cond);

    pthread_mutex_unlock(&mutex);

	pthread_exit(NULL);
} 