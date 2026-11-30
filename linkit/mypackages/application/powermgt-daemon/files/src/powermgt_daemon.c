/***********************************************************************
*	@file	powermgt_daemon.c
*	@brief	powermgt daemon to control status(on/off) of the SFP, CTM and
*			OTDR
*
*	This file contains API related to OTDR, CTM and SFP power management
*
***********************************************************************/



#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <signal.h>
#include "powermgt_daemon.h"
#include "logMgr.h"
#include "power_serial.h"
#include <sys/mman.h>
#include "power_i2c.h"
#include <errno.h>

#define POWERMGT_DMN_DEVICE_ON                      2007
#define POWERMGT_DMN_DEVICE_OFF                     2008
#define POWERMGT_DMN_DEVICE_POWERING_UP             2009
#define POWERMGT_DMN_DEVICE_FAILEDTO_INITIALIZE     2010
/**************************************************************************************************
*						GLOBAL
**************************************************************************************************/

/*mraa i2c context*/
mraa_i2c_context g_p_pwrmgt_ctx = NULL;

int g_i_serverId = 0;

int g_i_clientId = 0;

bool g_b_OTDRPoweringON = false;

static int *g_psi_insPoweringONFlag ;
#define OTDR_DUMP_TRACE "otdr dump trace"

/** Logger File Handler */
int g_i_lgrPowerMode = 2;
FILE *g_px_PowerLgrFileptr = NULL;


#define SOCK_PATH "/tmp/powermgt_daemon" //UNIX Socket PATH
#define POWER_LOG_FILE_PATH   "/var/log/POWER.log"
int ReadWritePwrPCF8575(uint8_t* io_ui8_pcf_data, bool i_b_forceON);

/**
 *  @brief   This function Checks the OTDR standard Erros
 *
 *  @param	 i_pc_responseBuff	Response buffer
 *  @return  On success, returns 0, On error returns 0-1.
 */

static int responseErrorCheck(char *i_pc_responseBuff)
{   if ((strstr(i_pc_responseBuff, "?Argument") != NULL) && (strstr(i_pc_responseBuff, "out of range") != NULL))
    {   return -1;
    }
    else if ((strstr(i_pc_responseBuff, "?Argument") != NULL) && (strstr(i_pc_responseBuff, "invalid") != NULL))
    {   return -1;
    }
    else if (strstr(i_pc_responseBuff, "?Unknown") != NULL)
    {   return -1;
    }
    return 0;
}

/**
 *
 *  @brief   This function remove spaces in a string
 *
 *  @param	 io_pui8_sourceBuff	 copy string to string pointer
 *  @return  On success, returns 0, On error returns 0-1.
 *
 */
static int remove_spaces(uint8_t* io_pui8_sourceBuff)
{   uint8_t* l_pui8_Dest = io_pui8_sourceBuff;
    do
    {   while ((*l_pui8_Dest == '\r') || (*l_pui8_Dest == '\n') || (*l_pui8_Dest == ' '))
        {   ++l_pui8_Dest;
        }
    }
    while ((*io_pui8_sourceBuff++ = *l_pui8_Dest++) != '\0');
    return 0;
}

/**
 * @brief This function checks the reponse of the MT command °C
 *
 * @param i_pui8_response response buffer
 * @return  On success returns 0 and error code otherwise.
 */
static int CheckMtResponse(uint8_t *i_pui8_response)
{   uint8_t *l_pui8_respPtr = NULL;
    uint8_t* l_pui8_val = NULL;
    int l_i_retProcessResp = -1;
    float l_f_mt = 0;

    do
    {   if( NULL == (l_pui8_respPtr = strstr((char *)i_pui8_response, "MT:")))
        {   break;
        }

        /** Process the Command to get the Output*/
        l_pui8_val  = strtok((char *) l_pui8_respPtr, ":");
        if (l_pui8_val != NULL)
        {   l_pui8_val = strtok(NULL, ":");
            if (l_pui8_val != NULL)
            {   l_i_retProcessResp = remove_spaces(l_pui8_val);
            }
        }
        else
        {   break;
        }
        if ((!l_i_retProcessResp) && (l_pui8_val != NULL))
        {   l_f_mt = strtof(l_pui8_val, NULL);
        }
        else
        {   break;
        }

        if((FP_NORMAL == fpclassify(l_f_mt)))
        {   return 0;
        }
    }
    while(0);

    return -1;
}

/**************************************************************************************************
 *  @brief           This function handle define signal.
 *
 *
 *  @param  		 i_i32_signum    signal number
 *
 *  @return          On success, exit(1)
 *
 **************************************************************************************************/

void powermgt_sighandler(int32_t i_i32_signum)
{   printf("\npowermgt_sighandler Caught signal %d coming out...\n",i_i32_signum);
    PowerManagementDeInit();
    if(g_i_serverId > 0)
    {   DEBUG("Closing the server connection \n");
        close(g_i_serverId);
        g_i_serverId = 0;
    }

    if(g_i_clientId > 0)
    {   DEBUG("Closing the client connection \n");
        close(g_i_clientId);
        g_i_clientId = 0;
    }
    exit(1);
}


/**************************************************************************************************
 * @brief   This function initializes bus and context
 *			initialize the global i2c context as a structure.
 *          If the bus cannot be initialized then initialize the context to NULL
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int PowerManagementInit()
{   int l_i_status = POWERMGT_SUCCESS;

    /* Initialize Logger */
    setLogOutput(LOG_OUTPUT_FILE);
    if (!g_px_PowerLgrFileptr)
        setFileLogInfo(&g_px_PowerLgrFileptr, POWER_LOG_FILE_PATH, NULL);
    setLogLevel(LOG_LEVEL_INFO);

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Entering into [%s]", __func__);

    do
    {   /** Power Management Init**/
        g_p_pwrmgt_ctx = mraa_i2c_init(I2C_BUS);

        if (!g_p_pwrmgt_ctx)
        {   l_i_status = POWERMGT_INIT_ERROR;
            break;
        }

        l_i_status = mraa_i2c_address(g_p_pwrmgt_ctx, PCF857X_ADDR);
        if(l_i_status != POWERMGT_SUCCESS)
        {   l_i_status =  POWERMGT_SET_ADDR_ERROR;
            break;

        }

        /*Run the device at 100kHz */
        l_i_status = mraa_i2c_frequency(g_p_pwrmgt_ctx, MRAA_I2C_STD);
        if (l_i_status != POWERMGT_SUCCESS)
            l_i_status = POWERMGT_FREQUENCY_ERROR;
    }
    while(0);

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s: Return Value: %d]", __func__, l_i_status);

    /* Deinit Logger in case power init fails */
    if (l_i_status && g_px_PowerLgrFileptr)
        logMgrClose(&g_px_PowerLgrFileptr);

    return l_i_status;
}
/**************************************************************************************************
 *
 * @brief   This function deinitialize the global i2c context
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int PowerManagementDeInit()
{   int l_i_status = POWERMGT_SUCCESS;

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Entering into [%s]", __func__);

    /** Power Management De-Init**/
    if (g_p_pwrmgt_ctx != NULL)
    {   l_i_status = mraa_i2c_stop(g_p_pwrmgt_ctx);

        if (l_i_status != POWERMGT_SUCCESS)
            l_i_status = POWERMGT_DEINIT_ERROR;

        g_p_pwrmgt_ctx = NULL;
    }

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s: Return Value: %d]", __func__, l_i_status);

    if (g_px_PowerLgrFileptr)
        logMgrClose(&g_px_PowerLgrFileptr);

    return l_i_status;
}

/**************************************************************************************************
 *
 * @brief   This function read a PCF8575
 *
 * @param   o_ui8_data returns requested number of bytes
 * @param   i_ui8_dataLen Read Buffer length
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int ReadPCF857x(uint8_t* o_ui8_data, uint8_t i_ui8_dataLen)
{   int l_i_status = POWERMGT_SUCCESS;
    int l_i_length = 0;

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Entering into [%s]", __func__);

    do
    {

        if(!g_p_pwrmgt_ctx)
        {   l_i_status = POWERMGT_CHECK_INIT_ERROR;
            break;
        }

        /* Read the data */
        l_i_length = mraa_i2c_read(g_p_pwrmgt_ctx, o_ui8_data, i_ui8_dataLen);
        if(l_i_length == 0)
        {   if(errno == 6)
            {   LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[ReadPCF857x function: NACK Received]");
            }
            l_i_status = POWERMGT_READ_ERROR;
        }


    }
    while(0);


    DEBUG("Read-bytes [ 0x%02X 0x%02X ]\n", o_ui8_data[0], o_ui8_data[1]);	//debug print remove.

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s Read-Bytes[ 0x%02X 0x%02X ] Return Value: %d]", __func__, o_ui8_data[0], o_ui8_data[1], l_i_status);

    return l_i_status;
}
/**************************************************************************************************
 *
 * @brief   This function write a PCF8575
 *
 * @param   o_ui8_data returns byte
 * @param   i_ui8_dataLen write Buffer length
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int WritePCF8575(uint8_t* o_ui8_data, uint8_t i_ui8_dataLen)
{   int l_i_status = POWERMGT_SUCCESS;
    int l_i_length = 0;

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Entering into [%s] Write-Bytes [ 0x%02X 0x%02X ]", __func__, o_ui8_data[0], o_ui8_data[1]);

    do
    {

        if(!g_p_pwrmgt_ctx)
        {   l_i_status = POWERMGT_CHECK_INIT_ERROR;
            break;
        }

        /* write the data */
        DEBUG("Write-bytes [ 0x%02X 0x%02X ]\n", o_ui8_data[0], o_ui8_data[1]);	//debug print remove.
        l_i_length =  mraa_i2c_write(g_p_pwrmgt_ctx, o_ui8_data, i_ui8_dataLen);
        if (l_i_length  == -1)
        {   if(errno == 6)
            {   LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[WritePCF8575 function: NACK Received]");
            }
            l_i_status = POWERMGT_WRITE_ERROR;
        }

    }
    while(0);

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s: Return Value: %d]", __func__, l_i_status);

    return l_i_status;
}

/**************************************************************************************************
 *
 * @brief   This function POWERING TIME, status thread
 *
 **************************************************************************************************/
void *OTDRPoweringOnTimer()
{   int l_i_ret_fn = -1;
    int l_i_retryCnt = 0;
    int l_i_maxRetry = 5;
    uint8_t l_pui8_otdrCmd[8] = "mt\r\n\0";
    uint8_t *l_pui8_resp_buf=NULL;
    uint8_t l_ui8_buff[MAX_BUFFER_SIZE] = {0};
    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));


    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Entering into [%s]", __func__);

    l_pui8_resp_buf = (uint8_t *)malloc(RESP_BUF*sizeof(unsigned char));
    if(l_pui8_resp_buf == NULL)     //TODO: Add malloc Error
    {   return NULL;
    }

    do
    {   /** Check the Retry count value*/
        if(l_i_retryCnt == l_i_maxRetry)
        {   l_ui8_buff[0] = 0x80;
            ReadWritePwrPCF8575(l_ui8_buff,0);
            g_psi_insPoweringONFlag[0] = 2;
            LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s: ]", __func__);
            if(l_pui8_resp_buf)
            {   free(l_pui8_resp_buf);
                l_pui8_resp_buf = NULL;
            }
            return NULL;
        }

        memset(l_pui8_resp_buf,0,RESP_BUF);
        l_i_ret_fn = parse_cmd(l_pui8_otdrCmd, l_pui8_resp_buf);
        if ((0 == l_i_ret_fn) && strlen(l_pui8_resp_buf))
        {   /** check sting matching condition here*/
            if(!CheckMtResponse(l_pui8_resp_buf))
            {   break;
            }

        }
        l_i_retryCnt++;
        DEBUG("Retry Count:%d\n", l_i_retryCnt);

        usleep(500000);
    }
    while(1);

    g_psi_insPoweringONFlag[0]  = 0;

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s: ]", __func__);
    if(l_pui8_resp_buf)
    {   free(l_pui8_resp_buf);
        l_pui8_resp_buf = NULL;
    }
    return NULL;
}

/**************************************************************************************************
 *
 * @brief   This function POWERING TIME, status thread
 *
 **************************************************************************************************/
void *SFPPoweringOnTimer()
{   int l_i_ret_fn = -1;
    int l_i_retryCnt = 0;
    uint8_t l_ui8_data = 0;
    uint8_t l_ui8_buff[MAX_BUFFER_SIZE] = {0};
    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));

    do
    {   /** Check the Retry count value*/
        if(l_i_retryCnt == 30)
        {   //May need to avoid for SFP FW v3, build2
            l_ui8_buff[0] = 0x20;
            ReadWritePwrPCF8575(l_ui8_buff, 0);
            g_psi_insPoweringONFlag[1] = 2;
            return NULL;
        }

        l_i_ret_fn = PowerMgtI2CReadByte(0xA0, 0, &l_ui8_data);
        if ( 0 == l_i_ret_fn )
        {   if(0xFF != l_ui8_data)
            {   break;
            }
        }
        else if(-2 == l_i_ret_fn )
        {   LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[SFP Powering ON function: NACK Received]");
        }
        l_i_retryCnt++;
        usleep(100000);
    }
    while(1);

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[SFP Powering ON function: Return Value: %d]",l_i_ret_fn);
    g_psi_insPoweringONFlag[1] = 0;
    return NULL;
}

int ReadWritePwrPCF8575(uint8_t* io_ui8_pcf_data, bool i_b_forceON)
{   int l_i_status = POWERMGT_SUCCESS;
    int l_pid_childpid = 0;
    uint8_t l_ui8_changedByte = io_ui8_pcf_data[0];	//pcf reads and write two bytes data only

    memset(io_ui8_pcf_data, 0, MAX_BUFFER_SIZE);

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Entering into [%s]", __func__);

    l_i_status = ReadPCF857x(io_ui8_pcf_data, PCF_DATA_LEN);

    if(l_i_status != 0)
        return l_i_status;


    switch(l_ui8_changedByte)
    {   case 0xFD :     //CTM reset mask
            io_ui8_pcf_data[0] &= 0xFD; //[p7-p0, p1 is for CTM reset, toggle the pin]
            l_i_status = WritePCF8575(io_ui8_pcf_data, PCF_DATA_LEN);
            if(l_i_status != POWERMGT_SUCCESS)
                break;

            sleep(0.5);

            io_ui8_pcf_data[0] |= (0xFF - 0xFD);
            l_i_status = WritePCF8575(io_ui8_pcf_data, PCF_DATA_LEN);
            break;
        case 0xBF :     //CTM power ON mask
            /* Make sure that all inputs line remian high, 1 */
            io_ui8_pcf_data[0] |= 0xD1;
            io_ui8_pcf_data[1] |= 0x1A;

            io_ui8_pcf_data[1] &= l_ui8_changedByte;

            l_i_status = WritePCF8575(io_ui8_pcf_data, PCF_DATA_LEN);
            break;
        case 0x40 :     //CTM power OFF mask
            /* Make sure that all inputs line remian high, 1 */
            io_ui8_pcf_data[0] |= 0xD1;
            io_ui8_pcf_data[1] |= 0x1A;

            io_ui8_pcf_data[1] |= l_ui8_changedByte;

            l_i_status = WritePCF8575(io_ui8_pcf_data, PCF_DATA_LEN);
            break;
        case 0xDF :     //SFP power ON
            /* Make sure that all inputs line remian high, 1 */
            io_ui8_pcf_data[0] |= 0xD1;
            io_ui8_pcf_data[1] |= 0x1A;

            io_ui8_pcf_data[1] &= l_ui8_changedByte;

            l_i_status = WritePCF8575(io_ui8_pcf_data, PCF_DATA_LEN);
            break;
        case 0x20:      //SFP power OFF
            /* Make sure that all inputs line remian high, 1 */
            io_ui8_pcf_data[0] |= 0xD1;
            io_ui8_pcf_data[1] |= 0x1A;

            io_ui8_pcf_data[1] |= l_ui8_changedByte;

            l_i_status = WritePCF8575(io_ui8_pcf_data, PCF_DATA_LEN);
            break;
        case 0x7F:      //OTDR power ON
            /* Make sure that all inputs line remian high, 1 */
            io_ui8_pcf_data[0] |= 0xD1;
            io_ui8_pcf_data[1] |= 0x1A;

            io_ui8_pcf_data[1] &= l_ui8_changedByte;

            l_i_status = WritePCF8575(io_ui8_pcf_data, PCF_DATA_LEN);
            break;
        case 0x80:      //OTDR power OFF
            /* Make sure that all inputs line remian high, 1 */
            io_ui8_pcf_data[0] |= 0xD1;
            io_ui8_pcf_data[1] |= 0x1A;

            io_ui8_pcf_data[1] |= l_ui8_changedByte;

            l_i_status = WritePCF8575(io_ui8_pcf_data, PCF_DATA_LEN);
            break;
        case 0x00 :     //SFP power status
            //Return Device power status
            if(((io_ui8_pcf_data[1] & 0x20) != 0) && ((g_psi_insPoweringONFlag[1] ) == 2))
            {   io_ui8_pcf_data[0] = 0x04;
                io_ui8_pcf_data[1] = 0x04;
                l_i_status = POWERMGT_DMN_DEVICE_FAILEDTO_INITIALIZE;
            }
            //Return Device power status
            else if((io_ui8_pcf_data[1] & 0x20) != 0)
            {   io_ui8_pcf_data[0] = 0x01;
                io_ui8_pcf_data[1] = 0x01;
                l_i_status = POWERMGT_DMN_DEVICE_OFF;
            }
            else if(((io_ui8_pcf_data[1] & 0x20) == 0) && ((g_psi_insPoweringONFlag[1] ) == 1))
            {   io_ui8_pcf_data[0] = 0x02;
                io_ui8_pcf_data[1] = 0x02;
                l_i_status = POWERMGT_DMN_DEVICE_POWERING_UP;
            }
            else if((io_ui8_pcf_data[1] & 0x20) == 0)
            {   io_ui8_pcf_data[0] = 0x03;
                io_ui8_pcf_data[1] = 0x03;
                l_i_status = POWERMGT_DMN_DEVICE_ON;
                g_psi_insPoweringONFlag[1] = 0;
            }
            break;
        case 0xFF :     //OTDR power status
            //Return Device power status
            if(((io_ui8_pcf_data[1] & 0x80) != 0) && ((g_psi_insPoweringONFlag[0] ) == 2))
            {   io_ui8_pcf_data[0] = 0x04;
                io_ui8_pcf_data[1] = 0x04;
                l_i_status = POWERMGT_DMN_DEVICE_FAILEDTO_INITIALIZE;
            }
            //Return Device power status
            else if((io_ui8_pcf_data[1] & 0x80) != 0)
            {   io_ui8_pcf_data[0] = 0x01;
                io_ui8_pcf_data[1] = 0x01;
                l_i_status = POWERMGT_DMN_DEVICE_OFF;
            }
            else if(((io_ui8_pcf_data[1] & 0x80) == 0) && ((g_psi_insPoweringONFlag[0] ) == 1))
            {   io_ui8_pcf_data[0] = 0x02;
                io_ui8_pcf_data[1] = 0x02;
                l_i_status = POWERMGT_DMN_DEVICE_POWERING_UP;
            }
            else if((io_ui8_pcf_data[1] & 0x80) == 0)
            {   io_ui8_pcf_data[0] = 0x03;
                io_ui8_pcf_data[1] = 0x03;
                l_i_status = POWERMGT_DMN_DEVICE_ON;
                g_psi_insPoweringONFlag[0] = 0;
            }
            break;
    }

    LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s: Return Value: %d]", __func__, l_i_status);

    return l_i_status;
}
int main(void)
{

    int l_i_len = 0;
    int l_i_readByte = 0;
    int l_i_remoteSize = 0;
    int l_i_funcRet = 0;

    struct sockaddr_un l_x_server = {0};
    struct sockaddr_un l_x_remote = {0};
    uint8_t l_ui8_buff[MAX_BUFFER_SIZE] = {0};
    pid_t l_pid_childpid = 0;

    /* signal handle for ctrl-c , ctrl-Z, ctrl-d ...*/
    signal(SIGINT,  powermgt_sighandler);
    signal(SIGHUP,  powermgt_sighandler);
    signal(SIGTSTP, powermgt_sighandler);
    signal(SIGQUIT, powermgt_sighandler);
    signal(SIGKILL, powermgt_sighandler);
    signal(SIGTERM, powermgt_sighandler);
    signal(SIGCHLD, SIG_IGN);

    g_psi_insPoweringONFlag = mmap(NULL, (sizeof(int) * 4), PROT_READ | PROT_WRITE,
                                   MAP_SHARED | MAP_ANONYMOUS, -1, 0);


    g_psi_insPoweringONFlag[0] = 0;
    g_psi_insPoweringONFlag[1] = 0;

    l_i_remoteSize = sizeof(l_x_remote);

    /** Initialize the power management */
    PowerManagementInit();

    if ((g_i_serverId = socket(AF_UNIX, SOCK_STREAM, 0)) == -1)
    {   perror("socket");
        if(g_i_serverId > 0)
        {   close(g_i_serverId);
            g_i_serverId = 0;
        }
        /** De-Initialize the power management */
        PowerManagementDeInit();
        exit(1);
    }

    l_x_server.sun_family = AF_UNIX;
    strcpy(l_x_server.sun_path, SOCK_PATH);
    unlink(l_x_server.sun_path);
    if (bind(g_i_serverId, (struct sockaddr *)&l_x_server, sizeof(l_x_server)) == -1)
    {   perror("bind");
        if(g_i_serverId > 0)
        {   close(g_i_serverId);
            g_i_serverId = 0;
        }
        /** De-Initialize the power management */
        PowerManagementDeInit();
        exit(1);
    }

    if (listen(g_i_serverId, 3) == -1)
    {   perror("listen");
        if(g_i_serverId > 0)
        {   close(g_i_serverId);
            g_i_serverId = 0;
        }
        /** De-Initialize the power management */
        PowerManagementDeInit();
        exit(1);
    }

    for(;;)
    {   DEBUG("Waiting for a connection...\n");
        /** Accept the all connections */
        if ((g_i_clientId = accept(g_i_serverId, (struct sockaddr *)&l_x_remote, &l_i_remoteSize)) == -1)
        {   perror("accept");
            if(g_i_serverId > 0)
            {   close(g_i_serverId);
                g_i_serverId = 0;
            }
            /** De-Initialize the power management */
            PowerManagementDeInit();
            exit(1);
        }

        DEBUG("Connected.\n");
        /** Create the child process which can send and recv. the data from the client */
        if((l_pid_childpid = fork()) == 0)
        {   if(g_i_serverId > 0)
            {   DEBUG("Closing the server connection \n");
                close(g_i_serverId);
                g_i_serverId = 0;
            }


            while(1)
            {   l_i_readByte = recv(g_i_clientId, l_ui8_buff, MAX_BUFFER_SIZE, 0);
                if (l_i_readByte <= 0)
                {   printf("Brekign the loop...\n");
                    if(g_i_clientId > 0)
                    {   close(g_i_clientId);
                        g_i_clientId = 0;
                    }
                    /** De-Initialize the power management */
                    PowerManagementDeInit();
                    exit(0);
                }


                DEBUG("Read Byte: <%d> received string:<%s>: <%d>\n", l_i_readByte, l_ui8_buff, strlen(l_ui8_buff)-1);

                /** Break the Loop */
                if(strncmp("exit", l_ui8_buff, 4) == 0)
                {   printf("Brekign the loop...\n");
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    if(g_i_clientId > 0)
                    {   close(g_i_clientId);
                        g_i_clientId = 0;
                    }
                    /** De-Initialize the power management */
                    PowerManagementDeInit();
                    exit(0);
                }
                /** OTDR ON */
                else if(strncmp("otdron", l_ui8_buff, 6) == 0)
                {   DEBUG("Powering on the otdr...\n");
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0xFF;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                    DEBUG("OTDR status...:%d\n", l_i_funcRet);
                    if(l_i_funcRet < 9)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                        l_ui8_buff[0] = 0x7F;
                        if((l_i_funcRet == POWERMGT_DMN_DEVICE_OFF) || (l_i_funcRet == POWERMGT_DMN_DEVICE_FAILEDTO_INITIALIZE))
                        {   l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);

                            if(l_i_funcRet)
                            {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                                {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                                }
                            }
                            else
                            {   g_psi_insPoweringONFlag[0]  = 1;
                                if((l_pid_childpid = fork()) == 0)
                                {   OTDRPoweringOnTimer();
                                    if(g_i_clientId > 0)
                                    {   close(g_i_clientId);
                                        g_i_clientId = 0;
                                    }
                                    exit(0);
                                }
                                else
                                {   LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s: Return Value: %d]", __func__, l_i_funcRet);
                                }
                                strcpy(l_ui8_buff, "OTDR On successfully");
                            }
                        }
                        else
                        {   strcpy(l_ui8_buff, "OTDR On successfully");
                        }

                    }
                    l_i_len = strlen(l_ui8_buff);
                }
                /** OTDR Force ON */
                else if(strncmp("otdrforceon", l_ui8_buff, 11) == 0)
                {   DEBUG("Powering on the otdr...\n");
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0x7F;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 1);
                    if(l_i_funcRet)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   g_psi_insPoweringONFlag[0]  = 0;
                        strcpy(l_ui8_buff, "OTDR On successfully");
                    }
                    l_i_len = strlen(l_ui8_buff);
                }

                /** OTDR OFF */
                else if(strncmp("otdroff", l_ui8_buff, 7) == 0)
                {   DEBUG("Powering off the otdr...\n");
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0x80;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    if(l_i_funcRet)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   strcpy(l_ui8_buff, "OTDR off successfully");
                        g_psi_insPoweringONFlag[0] = 0;
                    }
                    l_i_len = strlen(l_ui8_buff);
                }

                /** SFP ON */
                else if(strncmp("sfpon", l_ui8_buff, 5) == 0)
                {   DEBUG("Powering on the sfp...\n");
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0x00;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                    if(l_i_funcRet < 9)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                        l_ui8_buff[0] = 0xDF;
                        if((l_i_funcRet == POWERMGT_DMN_DEVICE_OFF) || (l_i_funcRet == POWERMGT_DMN_DEVICE_FAILEDTO_INITIALIZE))
                        {   l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                            if(l_i_funcRet)
                            {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                                {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                                }
                            }
                            else
                            {   g_psi_insPoweringONFlag[1] = 1;

                                if((l_pid_childpid = fork()) == 0)
                                {   SFPPoweringOnTimer();
                                    if(g_i_clientId > 0)
                                    {   close(g_i_clientId);
                                        g_i_clientId = 0;
                                    }
                                    exit(0);
                                }
                                else
                                {   LOG_INFO(&g_px_PowerLgrFileptr, NULL, g_i_lgrPowerMode, "POWER:[Exiting function: %s: Return Value: %d]", __func__, l_i_funcRet);
                                }
                                strcpy(l_ui8_buff, "SFP On successfully");
                            }
                        }
                        else
                        {   strcpy(l_ui8_buff, "SFP On successfully");
                        }
                    }
                    l_i_len = strlen(l_ui8_buff);
                }
                /** SFP Force ON */
                else if(strncmp("sfpforceon", l_ui8_buff, 10) == 0)
                {   DEBUG("Powering on the sfp...\n");
                    memset(l_ui8_buff, 0, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0xDF;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 1);
                    if(l_i_funcRet)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   g_psi_insPoweringONFlag[1] = 0;
                        strcpy(l_ui8_buff, "SFP On successfully");
                    }
                    l_i_len = strlen(l_ui8_buff);
                }

                /** SFP OFF */
                else if(strncmp("sfpoff", l_ui8_buff, 6) == 0)
                {   DEBUG("Powering off the sfp...\n");
                    memset(l_ui8_buff, 0, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0x20;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    if(l_i_funcRet)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   strcpy(l_ui8_buff, "SFP off successfully");
                        g_psi_insPoweringONFlag[1] = 0;
                    }
                    l_i_len = strlen(l_ui8_buff);
                }


                /** CTM ON */
                else if(strncmp("ctmon", l_ui8_buff, 5) == 0)
                {   DEBUG("Powering on the CTM...\n");
                    memset(l_ui8_buff, 0, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0xBF;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    if(l_i_funcRet)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   sleep(0.5);
                        memset(l_ui8_buff, 0, sizeof(l_ui8_buff));
                        l_ui8_buff[0] = 0xFD;
                        l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                        if(l_i_funcRet)
                        {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                            {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                            }
                        }
                        else
                        {   strcpy(l_ui8_buff, "CTM On successfully");
                        }
                    }
                    l_i_len = strlen(l_ui8_buff);
                }

                /** CTM OFF */
                else if(strncmp("ctmoff", l_ui8_buff, 6) == 0)
                {   DEBUG("Powering off the CTM...\n");
                    memset(l_ui8_buff, 0, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0x40;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    if(l_i_funcRet)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   strcpy(l_ui8_buff, "CTM off successfully");
                    }
                    l_i_len = strlen(l_ui8_buff);

                }

                /** Get OTDR Power Status */
                else if(strncmp("otdrstatus", l_ui8_buff, 10) == 0)
                {   DEBUG("Get OTDR Status...\n");
                    memset(l_ui8_buff, 0, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0xFF;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                    if(l_i_funcRet < 9)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                            l_i_len = strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   DEBUG("Read-bytes [ 0x%02X 0x%02X ]\n", l_ui8_buff[0], l_ui8_buff[1]);	//debug print remove.
                        l_i_len = PCF_DATA_LEN;
                    }

                }

                /** Get SFP Power Status */
                else if(strncmp("sfpstatus", l_ui8_buff, 9) == 0)
                {   DEBUG("Get SFP Status...\n");
                    memset(l_ui8_buff, 0, sizeof(l_ui8_buff));
                    l_ui8_buff[0] = 0x00;
                    l_i_funcRet = ReadWritePwrPCF8575(l_ui8_buff, 0);
                    if(l_i_funcRet < 9)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                            l_i_len = strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   DEBUG("Read-bytes [ 0x%02X 0x%02X ]\n", l_ui8_buff[0], l_ui8_buff[1]);	//debug print remove.
                        l_i_len = PCF_DATA_LEN;
                    }

                }

                /** Read PCF Status */
                else if(strncmp("pcfread", l_ui8_buff, 7) == 0)
                {   DEBUG("Read PCF Status...\n");
                    memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    l_i_funcRet = ReadPCF857x(l_ui8_buff, PCF_DATA_LEN);
                    if(l_i_funcRet)
                    {   if(strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]) < sizeof(l_ui8_buff))
                        {   strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[l_i_funcRet]);
                            l_i_len = strlen(g_cui8_pwrMgtErrStr[l_i_funcRet]);
                        }
                    }
                    else
                    {   DEBUG("Read-bytes [ 0x%02X 0x%02X ]\n", l_ui8_buff[0], l_ui8_buff[1]);	//debug print remove.
                        l_i_len = PCF_DATA_LEN;
                    }
                }
                else
                {   memset(l_ui8_buff, 0x00, sizeof(l_ui8_buff));
                    strcpy(l_ui8_buff, g_cui8_pwrMgtErrStr[POWERMGT_WRONG_CMD_ERROR]);
                    l_i_len = strlen(g_cui8_pwrMgtErrStr[POWERMGT_WRONG_CMD_ERROR]);
                }

                if (send(g_i_clientId, l_ui8_buff, l_i_len, 0) < 0)
                {   perror("send");
                }
            }
        }
        else
        {   if(g_i_clientId > 0)
            {   DEBUG("Closing the client connection \n");
                close(g_i_clientId);
                g_i_clientId = 0;
            }
        }

    }

    /** De-Initialize the power management */
    PowerManagementDeInit();

    if(g_i_serverId > 0)
    {   close(g_i_serverId);
        g_i_serverId = 0;
    }

    munmap(g_psi_insPoweringONFlag, (sizeof(int) * 4));
    return 0;
}
