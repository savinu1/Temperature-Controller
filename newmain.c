#include <xc.h>
#include <stdint.h>
#include <stdio.h>

// Configuration bits
#pragma config FOSC = HS        // Oscillator Selection bits (HS oscillator)
#pragma config WDTE = OFF       // Watchdog Timer Enable bit (WDT disabled)
#pragma config PWRTE = ON       // Power-up Timer Enable bit (PWRT enabled)
#pragma config BOREN = ON       // Brown-out Reset Enable bit (BOR enabled)
#pragma config LVP = OFF        // Low-Voltage (Single-Supply) In-Circuit Serial Programming Enable bit (RB3 is digital I/O, HV on MCLR must be used for programming)
#pragma config CPD = OFF        // Data EEPROM Memory Code Protection bit (Data EEPROM code protection off)
#pragma config WRT = OFF        // Flash Program Memory Write Enable bits (Write protection off; all program memory may be written to by EECON control)
#pragma config CP = OFF         // Flash Program Memory Code Protection bit (Code protection off)

// Define clock frequency for delay
#define _XTAL_FREQ 20000000 // 20 MHz

// Define LCD pins
#define RS PORTBbits.RB0
#define RW PORTBbits.RB1
#define EN PORTBbits.RB2

// Define DHT11 sensor pin
#define DHT11_Data_Pin PORTDbits.RD0
#define DHT11_Data_Pin_Direction TRISDbits.TRISD0

// LCD commands for positioning
#define FIRST_LINE 0x80
#define SECOND_LINE 0xC0

unsigned char Check_bit, Temp_byte_1, Temp_byte_2, RH_byte_1, RH_byte_2;
unsigned char Humidity, Temperature, Sumation;
char buffer[16];

// Function Prototypes
void lcd_init();
void lcd_cmd(unsigned char cmd);
void lcd_data(unsigned char data);
void lcd_string(const char *str);
void system_init();
void uart_init();
void uart_transmit(char data);
void uart_send_string(const char* str);
void clear_screen();
void introduction_screen();
void dht11_init();
void find_response();
char read_dht11();

void main() {
    system_init();
    uart_init();

    while (1) {
        __delay_ms(800);

        // Read from DHT11
        dht11_init();
        find_response();

        if (Check_bit == 1) {
            RH_byte_1 = read_dht11();
            RH_byte_2 = read_dht11();
            Temp_byte_1 = read_dht11();
            Temp_byte_2 = read_dht11();
            Sumation = read_dht11();

            if (Sumation == ((RH_byte_1 + RH_byte_2 + Temp_byte_1 + Temp_byte_2) & 0xFF)) {
                Humidity = RH_byte_1;
                Temperature = Temp_byte_1;
            } else {
                Humidity = 0;
                Temperature = 0;
            }
        } else {
            Humidity = 0;
            Temperature = 0;
        }

        // Display data on LCD
        lcd_cmd(FIRST_LINE);
        sprintf(buffer, "Temp: %02u%cC", Temperature, 0xDF);
        lcd_string(buffer);
        
        lcd_cmd(SECOND_LINE);
        sprintf(buffer, "Humidity: %02u%%", Humidity);
        lcd_string(buffer);
        
        // Send data to ESP8266 via UART
        sprintf(buffer, "T:%02u,H:%02u\n", Temperature, Humidity);
        uart_send_string(buffer);

        __delay_ms(2000);
    }
}

// LCD Initialization
void lcd_init() {
    __delay_ms(20);
    lcd_cmd(0x02);
    lcd_cmd(0x28);
    lcd_cmd(0x06);
    lcd_cmd(0x0C);
    lcd_cmd(0x01);
    __delay_ms(2);
}

// Send command to LCD
void lcd_cmd(unsigned char cmd) {
    PORTB = (cmd & 0xF0) | (PORTB & 0x0F);
    RS = 0;
    RW = 0;
    EN = 1;
    __delay_ms(1);
    EN = 0;
    PORTB = ((cmd << 4) & 0xF0) | (PORTB & 0x0F);
    EN = 1;
    __delay_ms(1);
    EN = 0;
}

// Send data to LCD
void lcd_data(unsigned char data) {
    PORTB = (data & 0xF0) | (PORTB & 0x0F);
    RS = 1;
    RW = 0;
    EN = 1;
    __delay_ms(1);
    EN = 0;
    PORTB = ((data << 4) & 0xF0) | (PORTB & 0x0F);
    EN = 1;
    __delay_ms(1);
    EN = 0;
}

// Send string to LCD
void lcd_string(const char *str) {
    while (*str) {
        lcd_data(*str++);
    }
}

// Initialize system
void system_init() {
    TRISB = 0x00; // Set all LCD pins as output
    TRISD = 0xFF; // Set RD0 as input for DHT11
    PORTB = 0x00;

    lcd_init();
    introduction_screen();
}

// UART Initialization
void uart_init() {
    TRISC6 = 0;  // TX pin as output
    TRISC7 = 1;  // RX pin as input
    SPBRG = 25;  // Baud rate 9600 for 16MHz clock
    BRGH = 1;    // High baud rate
    SYNC = 0;    // Asynchronous mode
    SPEN = 1;    // Enable serial port
    TXEN = 1;    // Enable transmitter
    CREN = 1;    // Enable receiver
}

// UART Transmit
void uart_transmit(char data) {
    while (!TXIF);  // Wait until buffer is empty
    TXREG = data;   // Transmit data
}

// UART Send String
void uart_send_string(const char* str) {
    while (*str) {
        uart_transmit(*str++);
    }
}

// Clear LCD screen
void clear_screen() {
    lcd_cmd(FIRST_LINE);
    lcd_string("                ");
    lcd_cmd(SECOND_LINE);
    lcd_string("                ");
}

// Introduction screen
void introduction_screen() {
    lcd_cmd(0x82);
    lcd_string("Smart Cooling");
    lcd_cmd(0xc4);
    lcd_string("System");
    __delay_ms(2000);
    clear_screen();
}

// DHT11 Initialization
void dht11_init() {
    DHT11_Data_Pin_Direction = 0; // Set RD0 as output
    DHT11_Data_Pin = 0; // Pull RD0 low
    __delay_ms(18);
    DHT11_Data_Pin = 1; // Pull RD0 high
    __delay_us(30);
    DHT11_Data_Pin_Direction = 1; // Set RD0 as input
}

// Check DHT11 response
void find_response() {
    Check_bit = 0;
    __delay_us(40);
    if (DHT11_Data_Pin == 0) {
        __delay_us(80);
        if (DHT11_Data_Pin == 1) {
            Check_bit = 1;
        }
        __delay_us(50);
    }
}

// Read data from DHT11
char read_dht11() {
    char data = 0, for_count;
    for (for_count = 0; for_count < 8; for_count++) {
        while (!DHT11_Data_Pin); // Wait for the pin to go high
        __delay_us(30);
        if (DHT11_Data_Pin == 0) {
            data &= ~(1 << (7 - for_count)); // Clear bit
        } else {
            data |= (1 << (7 - for_count)); // Set bit
            while (DHT11_Data_Pin); // Wait for the pin to go low
        }
    }
    return data;
}
