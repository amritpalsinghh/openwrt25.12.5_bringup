/*
* @file power_serial.c
*
* @brief This is source file for serial communication functions
* This serial communication functions used by power management daemon.
*
*/

#include <math.h>
#include "power_serial.h"


/*
*
*	@brief	This function is used to set th interface attributes for serial
*
*	@param	port fd, baud rate and parity
*
*	@return on success return 0 and on failure return -1
*/

int set_interface_attribs (int fd, int speed, int parity)
{

    struct termios tty;

    memset (&tty, 0, sizeof tty);

    if (tcgetattr (fd, &tty) != 0)
    {   perror ("error from tcgetattr");
        return -1;
    }

    cfsetospeed (&tty, speed);
    cfsetispeed (&tty, speed);

    tty.c_cflag = (tty.c_cflag & ~CSIZE) | CS8;
    tty.c_iflag &= ~IGNBRK;
    tty.c_lflag = 0;
    tty.c_oflag = 0;
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 5;

    tty.c_iflag &= ~(IXON | IXOFF | IXANY);

    tty.c_cflag |= (CLOCAL | CREAD);
    tty.c_cflag &= ~(PARENB | PARODD);
    tty.c_cflag |= parity;
    tty.c_cflag &= ~CSTOPB;
    tty.c_cflag &= ~CRTSCTS;

    if (tcsetattr (fd, TCSANOW, &tty) != 0)
    {   perror ("error from tcsetattr");
        return -1;
    }
    return 0;

}

/*
*	@brief	This function is used to wait to read from uart
*	@param	serial_port and blocking option
*	@retutn	on success 0 , on failure -1
*
*/

int set_blocking (int fd, int should_block)			 //Function to set read timeout blocking for Serial
{   struct termios tty;

    memset (&tty, 0, sizeof tty);

    if (tcgetattr (fd, &tty) != 0)
    {   perror ("error from set_blocking");
        printf("%d, %s\n", __LINE__, __func__);
        return -1;

    }

    tty.c_cc[VMIN]  = should_block ? 1 : 0;
    tty.c_cc[VTIME] = 5;

    if (tcsetattr (fd, TCSANOW, &tty) != 0)
    {   perror ("error from set_blocking");
        printf("%d, %s\n", __LINE__, __func__);
        return -1;

    }

    return 0;

}

/*
*   @brief This Function taking command string from main
*          Function and parse it and Write on respected
*          Serial Port as given in command String.
*  @param   cmd           command buffer
*  @param   response      response  buffer
*  @return  On success, returns 0, On error returns -1.
*/

int parse_cmd(uint8_t *cmd, uint8_t *response)
{   unsigned char serial_port[16] = "/dev/ttyS0";
    int	l_i_fd 			= 0;
    int l_i_index	 	= 0;
    int resp_len 		= 0;
    int len 			= 0;
    int l_i_ret 		= 0;
    int16_t  l_i16_retval 	= 0;
    uint32_t read_chunk 	= CHUNK_SIZE;
    uint32_t read_bytes 	= 0;
    uint32_t o_pui16_ResponseLen=0;
    uint32_t timeout 		= TIMEOUT;
    struct   timeval l_x_time 	= {0};
    fd_set   l_x_rfds;



    //open port path and set attributes

    l_i_fd = open(serial_port, O_RDWR | O_NOCTTY | O_SYNC);


    if (l_i_fd < 0)
    {   perror("error in file opening");
        return -1;
    }

    if(set_interface_attribs (l_i_fd, B115200, 0)==-1)
    {   close(l_i_fd);
        return -1;
    }


    if(set_blocking (l_i_fd, 0)==-1)
    {   close(l_i_fd);
        return -1;
    }


    tcflush(l_i_fd,TCIOFLUSH);

    //write command and read response

    do
    {   l_i_ret=write(l_i_fd,cmd,strlen(cmd)); //write command on serial
    }
    while(l_i_ret < 0 && errno == EINTR);

    if (l_i_ret<0)
    {   close(l_i_fd);
        perror("Write");
        return -1;
    }

    while(1)
    {   /* Watch stdin (filehandler 0) to see when it has input. */
        FD_ZERO(&l_x_rfds);
        FD_SET(l_i_fd, &l_x_rfds);

        /* Wait up to 1 s. */
        l_x_time.tv_sec = 0;
        l_x_time.tv_usec = TIMEOUT;

        /* select observe the filehandler get any data or not */
        l_i16_retval = select(l_i_fd+1, &l_x_rfds, NULL, NULL, &l_x_time);

        /* system error if select fails return -1 */
        if (l_i16_retval == -1)
        {   close(l_i_fd);
            return errno;
        }
        /* l_i16_retval is positive, data is available for read */
        else if (l_i16_retval > 0)
        {   // Data is available now
            if((read_bytes = read(l_i_fd, &response[o_pui16_ResponseLen], read_chunk)) < 1)
            {   //if read faiL
                close(l_i_fd);
                return errno;
            }
            else
            {   /* Read operation successful */
                o_pui16_ResponseLen += read_bytes;
            }
        }
        else
        {   if(o_pui16_ResponseLen != 0)
            {   break;
            }
            /* within timeout, there is no data is available on UART */
            else
            {   close(l_i_fd);
                return -1;
            }
        }
    }
    close(l_i_fd);

    return 0;

}

