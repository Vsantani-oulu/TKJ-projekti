
//Veeti Santaniemi, Vesa Jokela, Rami Hedemäki

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <pico/stdlib.h>

#include <FreeRTOS.h>
#include <task.h>

#include "tkjhat/sdk.h"

#define LED_SEND_DELAY_MS 500 //led on päällä 0,5s kun viesti lähetetään
// states
enum MAINstate {TX=1, RX, CURRENT_TX, CURRENT_RX};
enum MAINstate MAINcurrentState = TX;
enum TXstate {TX_LISTEN=1, TX_PRINT, TX_SUSPENDED};
enum TXstate TXcurrentState = TX_SUSPENDED;
enum TXmsg {TX_NOT_READY=1, TX_READY};
enum TXmsg message = TX_NOT_READY;
enum RXstate {RX_IDLE=1, RX_READ_USB, RX_DISPLAY, RX_SUSPENDED};
enum RXstate RXcurrentState = RX_SUSPENDED;
enum RXmsg {RX_NOT_READY=1, RX_READY};
enum RXmsg RXmessage = RX_NOT_READY;
enum updated {NOT_UPDATED=1, UPDATED};
enum updated RXserialUpdated = NOT_UPDATED;
// message variables
char pending_msg[100] = ""; //sens taskin koostama viesti
static char empty_msg[100] = ""; 
char RX_msg[100] = "";
static char RX_empty_msg[100] = "";
void MAINstateChanger(void * pvParameters);
// RX Prototypes
void startRX();
void stopRX();
void RX_stateChanger(void * pvParameters);
void RX_serial_task(void * pvParameters); 
void RX_outputTask(void * pvParameters);
void RX_recive_message(char msg);
void buzz_message();
void beep(char length); 
void translate_msg();
char translate_char(char word[]);
// RX end

// TX Prototypes
void startTX();
void stopTX();
static void valomerkki(int lenght); // valomerkki(merkin pituus)
static void btn_fxn(uint gpio, uint32_t eventMask); // tulee valomerkki ja viesti siirtyy lähetettäväksi
char asento_morseksi(float ax);
void sensor_task(void *arg);
// TX end

void MAINstateChanger(void * pvParameters){
    while(1){
        if (MAINcurrentState == TX){
            stopRX();
            startTX();
            MAINcurrentState = CURRENT_TX;
            //short sleep so that button cant re-change the state instantly if it wasnt pressed firmly enough
            sleep_ms(250);
        } else if (MAINcurrentState == RX){
            stopTX();
            startRX();
            MAINcurrentState = CURRENT_RX;
            //short sleep so that button cant re-change the state instantly if it wasnt pressed firmly enough
            sleep_ms(250);
        }
        //printf("%d",MAINcurrentState);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
//RX start
void startRX(){
    // Enable reciving messages by starting the RX state machine
    init_display();
    write_text("waiting");
    RXcurrentState = RX_IDLE;
    //By Veeti
}

void stopRX(){
    // Disable reciving messages by setting state to SUSPENDED 
    // also clear value of all global variables used in RX (RX_msg, message, serialUpdated)
    clear_display();
    stop_display();
    RXcurrentState = RX_SUSPENDED;
    memcpy(RX_msg, RX_empty_msg, strlen(RX_msg));
    RXmessage = RX_NOT_READY;
    RXserialUpdated = NOT_UPDATED;
    //By Veeti
}

void RX_stateChanger(void * pvParameters) {
    // Handles changing states
    while(1){
        if (RXcurrentState == RX_IDLE){
            RXserialUpdated = NOT_UPDATED;
            RXcurrentState = RX_READ_USB;
        } else if (RXcurrentState == RX_READ_USB && RXmessage == RX_READY){
            // Only change into display state if message is ready and currently reading usb
            RXmessage = RX_NOT_READY;
            RXcurrentState = RX_DISPLAY;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    //By Veeti
}

static void btn_fxn(uint gpio, uint32_t eventMask) {
    // Finishes messages during TX with button 1
    // Changes states with button 2
    if (gpio == BUTTON1){
        if (MAINcurrentState == CURRENT_TX) {
            TXcurrentState = TX_PRINT;
        }
    } else if (gpio == BUTTON2){
        if (MAINcurrentState == CURRENT_TX && TXcurrentState == TX_LISTEN){
            MAINcurrentState = RX;
        } else if (MAINcurrentState == CURRENT_RX && RXcurrentState == RX_READ_USB){
            MAINcurrentState = TX;
        }
     }
}


void RX_serial_task(void * pvParameters) {
    while(1){
        // MAINcurrentState has to be in CURRENT_RX so that if main state is change during transmission the serial task ends aswell 
        if (RXcurrentState == RX_READ_USB && MAINcurrentState == CURRENT_RX ){
            int ch = getchar_timeout_us(0);      
            if (ch >= 0) {
                RX_recive_message((char)ch);          
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
        }
    //By Veeti
}


void RX_outputTask(void * pvParameters) {
    //Buzz message, display it on lcd and then clear RX_msg
    //Task has a lower priority than the other ones, running only when the others are idle 
    while(1){
        if (RXcurrentState == RX_DISPLAY){
            buzz_message();
            translate_msg();
            RXcurrentState = RX_IDLE;
            memcpy(RX_msg, RX_empty_msg, strlen(RX_msg));
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    //By Veeti
}

void RX_recive_message(char msg){
    // Append input into RX_msg and set state of message to ready if its newline
    if (msg == '\n'){
        RXmessage = RX_READY;
    } else if(msg >= 0){
        sprintf(RX_msg+strlen(RX_msg), "%c", msg);
    }
    //By Veeti
}

void buzz_message() {
    // Iterates over the RX_msg and uses the buzzer to translate dots into short beeps and lines into long beeps
    int c;
    for (c = 0; c < strlen(RX_msg); c++){
        if (RX_msg[c] == '.'){
            beep('S');
        } else if (RX_msg[c] == '-'){
            beep('L');
        } else if (RX_msg[c] == ' '){
            sleep_ms(500);
        }
        //short sleep so that its easier to see when one blink ends and other starts
        sleep_ms(100);   
    }
    //By Veeti
}

void beep(char length) {
    // buzzes for either 300ms (long) or 100ms (short)
    // freq is 700hz
    if (length == 'L'){
        buzzer_play_tone(700, 300);
    } else if (length == 'S'){
        buzzer_play_tone(700, 100);
    }
    //By Veeti
}

void translate_msg(){
    // Iterate over RX_msg and translate it (outputted string includes spaces between words)
    int i;

    char empty_word[100] = "";
    char word_to_be_translated[100] = "";
    char sentance_to_be_built[100] = "";

    // Tried using strtok, did not find a simple way to have it include double spaces so wrote my own version of it
    for (i = 0; i < strlen(RX_msg); i++){
        if (RX_msg[i] != ' '){
            // add characters to the string that gets send to be translated (word_to_be_translated) if current char isint a space
            sprintf(word_to_be_translated+strlen(word_to_be_translated), "%c", RX_msg[i]);
        } else if (RX_msg[i] == ' ' && RX_msg[i+1] == ' '){
            // if current char and next char is a space, append translated morse character AND a single space to the final message
            sprintf(sentance_to_be_built+strlen(sentance_to_be_built), "%c ", translate_char(word_to_be_translated));
            memcpy(word_to_be_translated, empty_word, strlen(word_to_be_translated));
        } else {
            // if only current char is a space, translate the current character and append it to the final string without adding a space after
            sprintf(sentance_to_be_built+strlen(sentance_to_be_built), "%c", translate_char(word_to_be_translated));
            memcpy(word_to_be_translated, empty_word, strlen(word_to_be_translated));
        }
    }
    clear_display();
    write_text_xy(0, 0, sentance_to_be_built);
    //By Veeti
}

char translate_char(char word[]){
    // Translate given morse word into a character,
    // using a massive elif ladder because of: https://stackoverflow.com/questions/4014827/how-can-i-compare-strings-in-c-using-a-switch-statement 
    if (!strcmp(word, ".-")){
        return 'a';
    } else if (!strcmp(word, "-...")) {  
        return 'b';
    } else if (!strcmp(word, "-.-.")) {  
        return 'c';
    } else if (!strcmp(word, "-..")) {  
        return 'd';
    } else if (!strcmp(word, ".")) {  
        return 'e';
    } else if (!strcmp(word, "..-.")) {  
        return 'f';
    } else if (!strcmp(word, "--.")) {  
        return 'g';
    } else if (!strcmp(word, "....")) {  
        return 'h';
    } else if (!strcmp(word, "..")) {  
        return 'i';
    } else if (!strcmp(word, ".---")) {  
        return 'j';
    } else if (!strcmp(word, "-.-")) {  
        return 'k';
    } else if (!strcmp(word, ".-..")) {  
        return 'l';
    } else if (!strcmp(word, "--")) {  
        return 'm';
    } else if (!strcmp(word, "-.")) {  
        return 'n';
    } else if (!strcmp(word, "---")) {  
        return 'o';
    } else if (!strcmp(word, ".--.")) {  
        return 'p';
    } else if (!strcmp(word, "--.-")) {  
        return 'q';
    } else if (!strcmp(word, ".-.")) {  
        return 'r';
    } else if (!strcmp(word, "...")) {
        return 's';
    } else if (!strcmp(word, "-")) {  
        return 't';
    } else if (!strcmp(word, "..-")) {  
        return 'u';
    } else if (!strcmp(word, "...-")) {
        return 'v';  
    } else if (!strcmp(word, ".--")) {  
        return 'w';
    } else if (!strcmp(word, "-..-")) {
        return 'x';  
    } else if (!strcmp(word, "-.--")) {  
        return 'y';
    } else if (!strcmp(word, "--..")) { 
        return 'z'; 
    } else if (!strcmp(word, " ")) {  
        return ' ';
    } else if (!strcmp(word, "")) {
        return (char)0;
    } else{
        return '?';
    }
    //By Veeti
}
//RX END


// TX START

void startTX(){
    // Enable making and sending messages by starting the TX state machine
    TXcurrentState = TX_LISTEN;
    //by veeti
}

void stopTX(){
    // Disable making and sending messages by stopping the TX state machine
    // Also clear all TX related variables
    memcpy(pending_msg, empty_msg, strlen(pending_msg));
    TXcurrentState = TX_SUSPENDED;
    //by veeti
}
void valomerkki(int lenght) {
    toggle_led();
    sleep_ms(500);
    toggle_led();
    //vesa
}

void send_morse_code(const char morse[])
{
    fputs(morse, stdout);
    fputs("  \n", stdout);
    fflush(stdout);
    //rami
}

void TXstateChanger(void * pvParameters) {
    // Handles changing states
    while(1){
        if (TXcurrentState == TX_PRINT){
            valomerkki(300);
            send_morse_code(pending_msg);
            memcpy(pending_msg, empty_msg, strlen(pending_msg));
            TXcurrentState = TX_LISTEN;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

char asento_morseksi(float ax){
    if (ax > 0.75){
        return '.';  
    }

    if (ax < -0.75){
        return '-';
    }
    if (ax > -0.5 && ax < 0.5){
        return 'r'; //'reset' eli on laite käynyt yläasennossa
    }
    return '\0'; //bufferi asentojen välissä
    //vesa
}
void sensor_task(void *arg){
    float ax, ay, az;
    float gx, gy, gz;
    float temp;

    char symbol;
    char symbol2;
    int asentoReset = 1; //onko laite käynyt yläasennossa viime merkin jälkeen
    int spaceReady = 0; //onko yläasennossa oleva laite printannut välilyöntiä (1 -> voi printata spacen, 0 -> ei)
    int resetKesto = 0; //kauanko ollut yläasennossa, jotta tietää milloin pitää sprintf " "
    int cooldown = 0;
    //alustetaan sensorit
    sleep_ms(100);
    ICM42670_start_with_default_values();
    //task
    while(1){
            if (MAINcurrentState == CURRENT_TX){

                // check if ax remains unchanged (doesnt vibrate between two values for example) for 20 times and only after use symbol
                ICM42670_read_sensor_data(
                    &ax, &ay, &az,
                    &gx, &gy, &gz,
                    &temp
                );
                symbol = asento_morseksi(ax);
                symbol2 = asento_morseksi(ax);
                if (symbol == symbol2){
                    cooldown++;
                } else {
                    cooldown = 0;
                }
                //printf("symbol: %c, resetKesto: %d, spaceReady: %d",symbol,resetKesto,spaceReady);
                if (cooldown >= 15){
                    if(symbol == 'r'){ //laite on yläasennossa
                        asentoReset = 1;
                        resetKesto++;
                        if(resetKesto >= 6 && spaceReady){ //0,5 s kohdalla
                            sprintf(
                                pending_msg + strlen(pending_msg),
                                " "
                            );
                            spaceReady = 0;

                        }
                    } 
                    
                    else if(symbol != '\0')
                    {   
                        resetKesto = 0;
                        if(asentoReset) //jos laite on käynyt yläasennossa edellisen merkin jälkeen
                        {  
                            sprintf(
                                pending_msg + strlen(pending_msg),
                                "%c",
                                symbol
                            );
                            resetKesto = 0;
                            spaceReady = 1;
                            asentoReset = 0; //pitää käydä yläasennossa uudestaan ennen seuraavaa merkkiä

                        }
                    }
                    //muuten symbol == '\0' ei aiheuta toimenpiteitä
                    cooldown = 0;
                }
            } else {
                    asentoReset = 1; //onko laite käynyt yläasennossa viime merkin jälkeen
                    spaceReady = 0; //onko yläasennossa oleva laite printannut välilyöntiä (1 -> voi printata spacen, 0 -> ei)
                    resetKesto = 0; //kauanko ollut yläasennossa, jotta tietää milloin pitää sprintf " "
                    cooldown = 0;
            }
        vTaskDelay(pdMS_TO_TICKS(10));
        }

    //vesa
}
//  TX END
int main() {

    stdio_init_all();
    init_hat_sdk();

    // the imu is innited early so that it has time to start
    init_ICM42670();
    sleep_ms(300); //Wait some time so initialization of USB and hat is done.


    // Alusta painike ja LED ja rekisteröi vastaava keskeytys.
    // Keskeytyskäsittelijä on määritelty yläpuolella nimellä btn_fxn
    init_sw1();
    init_sw2();
    init_led();
    init_buzzer();
    init_display();

    gpio_set_irq_enabled_with_callback(BUTTON1, GPIO_IRQ_EDGE_FALL, true, btn_fxn);
    gpio_set_irq_enabled_with_callback(BUTTON2, GPIO_IRQ_EDGE_FALL, true, btn_fxn);
    TaskHandle_t sensorTaskHandle, TXstateChangerHandle, RXstateChangerHandle, RXserialTaskHandle, RXoutputTaskHandle, MAINstateChangerHandle = NULL;

    BaseType_t result = xTaskCreate(MAINstateChanger,   // (en) Task function
        "main stateChanger",                   // (en) Name of the task 
        1024,                    // (en) Size of the stack for this task (in words). Generally 1024 or 2048
        NULL,                    // (en) Arguments of the task 
        2,                       // (en) Priority of this task
        &MAINstateChangerHandle);     // (en) A handle to control the execution of this task
    if(result != pdPASS) {
        printf("Output Task created failed\n");
        return 0;
    }
    result = xTaskCreate(TXstateChanger,   // (en) Task function
        "stateChanger",                   // (en) Name of the task 
        1024,                    // (en) Size of the stack for this task (in words). Generally 1024 or 2048
        NULL,                    // (en) Arguments of the task 
        2,                       // (en) Priority of this task
        &TXstateChangerHandle);     // (en) A handle to control the execution of this task
    if(result != pdPASS) {
        printf("state changer Task created failed\n");
        return 0;
    }    

    result = xTaskCreate(RX_stateChanger,   // (en) Task function
        "stateChanger",                   // (en) Name of the task 
        1024,                    // (en) Size of the stack for this task (in words). Generally 1024 or 2048
        NULL,                    // (en) Arguments of the task 
        2,                       // (en) Priority of this task
        &RXstateChangerHandle);     // (en) A handle to control the execution of this task
    if(result != pdPASS) {
        printf("state changer Task created failed\n");
        return 0;
    }    
    result = xTaskCreate(RX_serial_task,   // (en) Task function
        "serial",                   // (en) Name of the task 
        1024,                    // (en) Size of the stack for this task (in words). Generally 1024 or 2048
        NULL,                    // (en) Arguments of the task 
        2,                       // (en) Priority of this task
        &RXserialTaskHandle);     // (en) A handle to control the execution of this task
    if(result != pdPASS) {
        printf("Serial Task created failed\n");
        return 0;
    }
    result = xTaskCreate(RX_outputTask,   // (en) Task function
        "output",                   // (en) Name of the task 
        2048,                    // (en) Size of the stack for this task (in words). Generally 1024 or 2048
        NULL,                    // (en) Arguments of the task 
        2,                       // (en) Priority of this task
        &RXoutputTaskHandle);     // (en) A handle to control the execution of this task
    if(result != pdPASS) {
        printf("Output Task created failed\n");
        return 0;
    }
    result = xTaskCreate(sensor_task, // Task function
        "sensor", // Name of the task
        1024, // Size of the stack for this task (in words).
        NULL, // Arguments of the task 
        2, // Priority of this task
        &sensorTaskHandle //A handle to control the execution of this task
    );
    if(result != pdPASS) {
        printf("Sensor Task created failed\n");
        return 0;
    }
    // Start the scheduler (never returns)
    vTaskStartScheduler();
    // Never reach this line.
    return 0;

    //vesa
}