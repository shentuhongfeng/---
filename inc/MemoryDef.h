#ifndef MEMORYDEF_H_
#define MEMORYDEF_H_

#include "Types.h"
#include "edma.h"


//#define __TI_EABI__
//#define _TMS320C6X

/************************************************************
 * [24,23]  00/RW EPn	10/WR PKTEND	11/RD EPn FLAG
 * [22,21]  EPn ADDR
 * *********************************************************/
#define false 0
#define true 1

#define CS4_EP4USB_WRITEDATA   (volatile signed short *)0x64200000
#define CS4_EP4USB_READFLAG    (volatile signed short *)0x65a00000
#define CS4_EP4USB_WRITEPKTEND (volatile signed short *)0x65200000

#define CS4_EP6USB_WRITEDATA   (volatile signed short *)0x64400000
#define CS4_EP6USB_READFLAG    (volatile signed short *)0x65c00000
#define CS4_EP6USB_WRITEPKTEND (volatile signed short *)0x65400000

#define CS4_EP2USB_READDATA    (volatile signed short *)0x64000000
#define CS4_EP2USB_READFLAG    (volatile signed short *)0x65800000

#define CS4_EP8USB_WRITEDATA   (volatile signed short *)0x64600000
#define CS4_EP8USB_READFLAG    (volatile signed short *)0x65e00000
#define CS4_EP8USB_WRITEPKTEND (volatile signed short *)0x65600000

#define CS3_SET_ADCH           (volatile signed short *)0x62200000
#define CS3_SET_ADCLK          (volatile signed short *)0x62400000
#define CS3_SET_DGC            (volatile signed short *)0x62600000
#define CS3_SET_BLKLTH         (volatile signed short *)0x62800000
#define CS3_SET_WKMOD          (volatile signed short *)0x62a00000 
#define CS3_SET_300HZ          (volatile signed short *)0x62C00000
#define CS3_SET_SYN            (volatile signed short *)0x62E00000
#define CS3_SET_ADJUST         (volatile signed short *)0x63200000

unsigned short usb_buffer[1024*30]={0};
unsigned int usbcnt = 0,readusbcnt=0;

unsigned short usb_plusebuffer[1024*20]={0};
unsigned int usbplusecnt = 0;
unsigned short usbpluseflag=0;
unsigned int sonicn=0,plusen=0;
unsigned char sonicnflag =1;
unsigned int osiusbplusecnt = 0;

#pragma DATA_SECTION (ddr_buffer, ".datadefine");
#pragma DATA_ALIGN(ddr_buffer,64);
signed short ddr_buffer[1024*1024*8] = {0};  //8M word

signed short *usb_src_base,*usb_dst;

unsigned short FDGCVAL[3] = {0x2c,0x60,128};
unsigned short CCLONOFFVAL[3] = {0x56,0x01,0x01};  //RA0 1
unsigned short COREONOFFVAL[3] = {0x56,0x03,0x04};  //RA2 1
unsigned short RA0L[3] = {0x56,0x01,0x00};
unsigned short RA0H[3] = {0x56,0x01,0x01};
unsigned short RA1L[3] = {0x56,0x02,0x00};
unsigned short RA1H[3] = {0x56,0x02,0x02};
unsigned short RB0L[3] = {0x56,0x0a,0x00};
unsigned short RB0H[3] = {0x56,0x0a,0x01};
unsigned short RB1L[3] = {0x56,0x09,0x00};
unsigned short RB1H[3] = {0x56,0x09,0x02};



unsigned short DGCVAL= 0;

unsigned short RdIndexCnt = 1;

//下发的解码参数命令
typedef struct DecodeParam
{
	unsigned short Syn_Lth; //未使用
	unsigned short Dec_Lth;//未使用
	unsigned short Slop   ; //2000
	unsigned short Adjust ; //未使用
}DecodeParam;
DecodeParam c_DecodeParam;

//下发的示波器参数命令
typedef struct OsiParam
{
	unsigned short Sample_Lth;// = 512
	unsigned short Sample_Grid;// = 1
	unsigned short OpenOsiFlag;	// = 0
}OsiParam;
OsiParam c_OsiParam;
unsigned char OsiFlag=0;

#define SOC_EDMA30CC_0_REGS   (0x01C00000)
#define SOC_EDMA31CC_0_REGS   (0x01E30000)

#define EDMA3_0_ESR	    *(uint32_t *)0x01C01010
#define EDMA3_0_EECR	*(uint32_t *)0x01C01028
#define EDMA3_0_EESR	*(uint32_t *)0x01C01030
#define EDMA3_0_IECR	*(uint32_t *)0x01C01058
#define EDMA3_0_IESR	*(uint32_t *)0x01C01060
#define EDMA3_0_IPR		*(uint32_t *)0x01C01068
#define EDMA3_0_ICR		*(uint32_t *)0x01C01070 
#define EDMA3_0_EMCR	*(uint32_t *)0x01C00308 
#define EDMA3_0_SECR	*(uint32_t *)0x01C01040
#define EDMA3_0_ECR		*(uint32_t *)0x01C01008

#define EDMA3_1_ESR		*(uint32_t *)0x01E32010
#define EDMA3_1_EECR	*(uint32_t *)0x01E32028
#define EDMA3_1_EESR	*(uint32_t *)0x01E32030
#define EDMA3_1_IECR	*(uint32_t *)0x01E32058
#define EDMA3_1_IESR	*(uint32_t *)0x01E32060
#define EDMA3_1_IPR		*(uint32_t *)0x01E32068
#define EDMA3_1_ICR		*(uint32_t *)0x01E32070 
#define EDMA3_1_EMCR	*(uint32_t *)0x01E30308 
#define EDMA3_1_SECR	*(uint32_t *)0x01E32040
#define EDMA3_1_ECR		*(uint32_t *)0x01E32008

#define EDMA3_UART0TX_BASE       0x01C04120
#define PaRAM127_PARAM_BASE      0x01C04FE0

struct EDMA3CC_PaRAM
{
   volatile uint32_t OPT;
   volatile uint16_t *SRC;
   volatile uint32_t A_B_CNT;
   volatile uint16_t *DST;
   volatile uint32_t SRC_DST_BIDX;
   volatile uint32_t LINK_BCNTRLD;
   volatile uint32_t SRC_DST_CIDX;
   volatile uint32_t CCNT;
};

#define EDMA3_UART0TX		(struct EDMA3CC_PaRAM *)EDMA3_UART0TX_BASE
#define EDMA3CC_PaRAM127	(struct EDMA3CC_PaRAM *)PaRAM127_PARAM_BASE

unsigned int chType     = EDMA3_CHANNEL_TYPE_DMA;
unsigned int chNum      = 0;
unsigned int tccNum     = 0;
unsigned int edmaTC     = 0;
unsigned int syncType   = EDMA3_SYNC_A;
unsigned int trigMode   = EDMA3_TRIG_MODE_MANUAL;
unsigned int evtQ       = 0;/* Event Queue used */

unsigned int USB_chType     = EDMA3_CHANNEL_TYPE_DMA;
unsigned int USB_chNum      = 0;
unsigned int USB_tccNum     = 0;
unsigned int USB_edmaTC     = 0;
unsigned int USB_syncType   = EDMA3_SYNC_A;
unsigned int USB_trigMode   = EDMA3_TRIG_MODE_MANUAL;
unsigned int USB_evtQ       = 0;/* Event Queue used */

const unsigned int bitn[36][3]={{0,0,0},{2,0,0},{1,0,0},	
	{0,(unsigned int)1<<31,0},{0,1<<30,0},{0,1<<29,0},{0,1<<28,0},
	{0,1<<27,0},{0,1<<26,0},{0,1<<25,0},{0,1<<24,0},
	{0,1<<23,0},{0,1<<22,0},{0,1<<21,0},{0,1<<20,0},
	{0,1<<19,0},{0,1<<18,0},{0,1<<17,0},{0,1<<16,0},
	{0,1<<15,0},{0,1<<14,0},{0,1<<13,0},{0,1<<12,0},
	{0,1<<11,0},{0,1<<10,0},{0,1<<9,0},	{0,1<<8,0},	
	{0,1<<7,0},	{0,1<<6,0},	{0,1<<5,0},	{0,1<<4,0},	
	{0,1<<3,0},	{0,1<<2,0},	{0,1<<1,0},	{0,1<<0,0},
	{0,0,1}	};
		
struct GPIO_REGISTER01
{
	volatile unsigned int DIR01;			//0X01E2 6010
	volatile unsigned int OUT_DATA01;		//0X01E2 6014
	volatile unsigned int SET_DATA01;		//0X01E2 6018
	volatile unsigned int CLR_DATA01;		//0X01E2 601C
	volatile unsigned int IN_DATA01;		//0X01E2 6020
	volatile unsigned int SET_RIS_TRIG01;	//0X01E2 6024
	volatile unsigned int CLR_RIS_TRIG01;	//0X01E2 6028
	volatile unsigned int SET_FAI_TRIG01;	//0X01E2 602C
	volatile unsigned int CLR_FAI_TRIG01;	//0X01E2 6030
	volatile unsigned int INTSTAT01;		//0X01E2 6034
};
struct GPIO_REGISTER23
{
	volatile unsigned int DIR23;			//0X01E2 6038
	volatile unsigned int OUT_DATA23;		//0X01E2 603C
	volatile unsigned int SET_DATA23;		//0X01E2 6040
	volatile unsigned int CLR_DATA23;		//0X01E2 6044
	volatile unsigned int IN_DATA23;		//0X01E2 6048
	volatile unsigned int SET_RIS_TRIG23;	//0X01E2 604C
	volatile unsigned int CLR_RIS_TRIG23;	//0X01E2 6050
	volatile unsigned int SET_FAI_TRIG23;	//0X01E2 6054
	volatile unsigned int CLR_FAI_TRIG23;	//0X01E2 6058
	volatile unsigned int INTSTA23;			//0X01E2 605C
};
struct GPIO_REGISTER45
{
	volatile unsigned int DIR45;			//0X01E2 6060
	volatile unsigned int OUT_DATA45;		//0X01E2 6064
	volatile unsigned int SET_DATA45;		//0X01E2 6068
	volatile unsigned int CLR_DATA45;		//0X01E2 606c
	volatile unsigned int IN_DATA45;		//0X01E2 6070
	volatile unsigned int SET_RIS_TRIG45;	//0X01E2 6074
	volatile unsigned int CLR_RIS_TRIG45;	//0X01E2 6078
	volatile unsigned int SET_FAI_TRIG45;	//0X01E2 607c
	volatile unsigned int CLR_FAI_TRIG45;	//0X01E2 6080
	volatile unsigned int INTSTA45;			//0X01E2 6084
};
struct GPIO_REGISTER67
{
	volatile unsigned int DIR67;			//0X01E2 6088
	volatile unsigned int OUT_DATA67;		//0X01E2 608C
	volatile unsigned int SET_DATA67;		//0X01E2 6090
	volatile unsigned int CLR_DATA67;		//0X01E2 6094
	volatile unsigned int IN_DATA67;		//0X01E2 6098
	volatile unsigned int SET_RIS_TRIG67;	//0X01E2 609C
	volatile unsigned int CLR_RIS_TRIG67;	//0X01E2 60A0
	volatile unsigned int SET_FAI_TRIG67;	//0X01E2 60A4
	volatile unsigned int CLR_FAI_TRIG67;	//0X01E2 60A8
	volatile unsigned int INTSTA67;			//0X01E2 60AC
};
struct GPIO_REGISTER8
{
	volatile unsigned int DIR8;				//0X01E2 60B0
	volatile unsigned int OUT_DATA8;		//0X01E2 60B4
	volatile unsigned int SET_DATA8;		//0X01E2 60B8
	volatile unsigned int CLR_DATA8;		//0X01E2 60BC
	volatile unsigned int IN_DATA8;			//0X01E2 60C0
	volatile unsigned int SET_RIS_TRIG8;	//0X01E2 60C4
	volatile unsigned int CLR_RIS_TRIG8;	//0X01E2 60C8
	volatile unsigned int SET_FAI_TRIG8;	//0X01E2 60CC
	volatile unsigned int CLR_FAI_TRIG8;	//0X01E2 60D0
	volatile unsigned int INTSTA8;			//0X01E2 60D4
};
struct GPIO_REGISTER
{
	volatile unsigned int REV;				//0X01E2 6000
	volatile unsigned int RESERVED;			//0X01E2 6004
	volatile unsigned int BINTEN; 			//0X01E2 6008
	volatile unsigned int RESERVE1;			//0X01E2 600C
	volatile struct GPIO_REGISTER01 GPIO_01;		//0X01E2 6010 -0X01E2 6034
	volatile struct GPIO_REGISTER23 GPIO_23;		//0X01E2 6038 -0X01E2 605C
	volatile struct GPIO_REGISTER45 GPIO_45;		//0X01E2 6060 -0X01E2 6084
	volatile struct GPIO_REGISTER67 GPIO_67;		//0X01E2 6088 -0X01E2 60AC
	volatile struct GPIO_REGISTER8  GPIO_8;			//0X01E2 60B0 -0X01E2 60D4
};
#define GPIO_BASE_ADDR	0X01E26000
struct GPIO_REGISTER*GPIO=(struct GPIO_REGISTER*)GPIO_BASE_ADDR;

#endif /*MEMORYDEF_H_*/


