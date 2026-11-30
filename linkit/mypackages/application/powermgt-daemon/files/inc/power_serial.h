/*
* @file power_serial.h
* @brief serial header file for Power management daemon which contains all function prototype and inclusion of headers.
*
*/


#ifndef POWER_SERIAL_H_
#define POWER_SERIAL_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <termios.h>
#include <unistd.h>
#include <time.h>
#include <stdint.h>
#define RESP_BUF		1024
#define CHUNK_SIZE		512
#define TIMEOUT			1000000

int set_interface_attribs (int fd, int speed, int parity); //function is used to set th interface attributes for serial
int set_blocking (int fd, int should_block); //function is used to wait to read from uart
int hex_conversion(unsigned char* hex_command); //Function converts char-string into hex-string
int parse_cmd(uint8_t *cmd, uint8_t *response);		// Function to open serial port parsing command and read response and print on console.
#endif
