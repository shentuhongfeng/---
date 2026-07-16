//已八发八收进行注释讲解
//同步头1600+声波1600+脉冲22400
#ifndef SYN_H_
#define SYN_H_

#include"MemoryDef.h"
#include "evmomapl138_uPP.h"

#define PAR_AND	0x7fffff    //8M缓存
#define CAPSYN		0
#define SYNFRAME	1
#define SONIC		2
#define CNT			3	
#define	REPEAD		4
#define IGNOR		5

#define FHPeakToLSyncEdge 100   //First Head Peak To Last Sync Edge  同步头第一个峰值位置距离同步头切换通道的后沿距离
#define Pre_QuietToAllSync 100   //开始检测同步头到第一个同步头峰值为前静噪区，包含上同步头后面的峰值，则需要加上该值，理论上小于等于FHPeakToLSyncEdge

short Dbuf[1500];
short PeakBuf[1050];
unsigned short State_Tab[100][10];
short Tab_Index;
short CblSubPro;
short CblMainPro;
short Syn_Edge;
static unsigned int Repead_Cnt = 0;
static unsigned int temp = 0;
unsigned short successnum=0;
unsigned short errornum = 0;
//unsigned short JointPosition=0;
unsigned short PHeadCnt = 0;
unsigned short NHeadCnt = 0;
unsigned short HeadIndex = 0;

extern unsigned int WrLineCount;

extern void UPPCHA_init(void);
extern void INVERSE_TPn(char n);
extern void SET1_TPn(char n);
extern void CLR_TPn(char n);



struct	Str_Frame							//用于FPGA产生选通信号
{
	unsigned short		SynWide;			//同步区宽度	      1600
	unsigned short		SynChannel;			//同步区选通地址       2 
	unsigned short		SnoicWide;			//声波区宽度                 1600
	unsigned short		SnoicChannel;		//声波区选通地址       1
	unsigned short		PluseWide;			//计数区宽度                 22400
	unsigned short		PulseChannel;		//计数区地址                 11
	unsigned short		ShiftCnt;           //通道偏移调整阀值  50
	int		Adjust;
}Par_Frame;

struct Str_Syn								//寻找同步头需要的参数
{
	unsigned short	Frame_Lth;						//一帧信号长度
	unsigned short	Pre_Quiet;						//同步头前静噪区
	unsigned short	Pre_Skew;						//前静噪检测长度
	unsigned short	SynP_Wide;						//同步头脉冲总宽度(2个脉冲的总宽度)
	short	PostLevel;						//正门槛
	short	NegLevel;						//负门槛
	short	Slope;							//斜率
}Par_Syn;

struct Str_PCnt								//计数区参数
{
	short PostLevel;						//正门槛
	short NegLevel;							//负门槛
	short Slop;								//斜率
	short PulseWide;
}Par_Cnt;

struct Str_LastPeak
{
	int PreWide;
	int Index;
	short ADData;
}LastPeak;
	
struct Str_Index
{
	unsigned int RdIndex;
	unsigned int WrIndex;
	unsigned int DealLth;
	int BeginIndex;
	int FieldLth;
	int SumLth;
	int FrameLth;
}Par_DDR;

struct Str_Variant
{
	short UpCnt;
	short DnCnt;
	int MonitorCnt;
	int SumCnt;
}Var_CNT;

struct Str_Variant_GetPeak
{
	short Begin_I;
	short Begin_Index;
}Var_Peak;


void Initial(void)
{
	Par_Frame.Adjust=0;	
	Tab_Index=0;
	Syn_Edge=0;
	CblMainPro=State_Tab[0][0];
	CblSubPro=0;
	
	LastPeak.PreWide = 0;
	LastPeak.Index = 0;
	LastPeak.ADData = 0;

	Var_CNT.DnCnt=0;
	Var_CNT.UpCnt=0;
	Var_CNT.MonitorCnt=0;
	Var_CNT.SumCnt=0;

	Var_Peak.Begin_I=0;
	Var_Peak.Begin_Index=0;

	Par_DDR.DealLth=0;
	Par_DDR.RdIndex=0;
	Par_DDR.WrIndex=0;
	Par_DDR.FieldLth=0;
	Par_DDR.SumLth=0;
	Par_DDR.BeginIndex=0;
	
	RdIndexCnt = 1;
	osiusbplusecnt = 0;
	
	*(CS3_SET_SYN) = Par_Frame.SynWide;
	*(CS3_SET_SYN) = Par_Frame.SynChannel;
	*(CS3_SET_SYN) = Par_Frame.SnoicWide;
	*(CS3_SET_SYN) = Par_Frame.SynChannel;
	*(CS3_SET_SYN) = Par_Frame.PluseWide;
	*(CS3_SET_SYN) = Par_Frame.SynChannel;	
}
/*************************************************************
Total_Lth:最多处理的数据
Frame_Lth：理想自己设定的一个数据值，比Total_Lth小一个同步头宽度
Begin_Index：当上次找到峰值的最后一个点在大于Frame_Lth,小于Total_Lth中时设置为1
Begin_i: 当上次找到峰值的最后一个点在大于Frame_Lth,小于Total_Lth中时设置为该峰值位置-Frame_Lth
Gate_Slop：未使用
Gate_NegLevel：阈值
Gate_PostLevel：阈值
 * ***********************************************************/
short Getpeak( short Total_Lth,
			   short Frame_Lth,
			   short Begin_Index,
			   short Begin_i,
			   short Gate_Slop,
			   short Gate_NegLevel,
			   short Gate_PostLevel
			 )
{
	register unsigned short i,begin;
	register short index,sta;
	begin=0;
	sta=0;
	i=Begin_i;
	index=Begin_Index;
	PeakBuf[0]=0;
	while(i<Total_Lth)
	{
		switch(sta)
		{
		case 0:					//第一个跳变沿
			if(Dbuf[i]<Gate_NegLevel)//负峰下降沿
			{
				begin=i;
				sta=1;
			}
			else if(Dbuf[i]>Gate_PostLevel)	//正峰上升沿
			{
				begin=i;
				sta=2;
			}
			i++;
			break;
		case 1:					//负峰的上升沿
			if(Dbuf[i]>Gate_NegLevel)
			{
				PeakBuf[index]=(begin+i)>>1; //右移一位，即刚好下降沿与上升沿与负阈值的交会点的中点，理论上为极值
				sta=0;
				if(PeakBuf[index]>Frame_Lth)//尖峰出现在下一帧
				{
					return index+1;
				}
				else
					index+=1;
			}
			i++;
			break;
		case 2:				//正峰的下降沿
			if(Dbuf[i]<Gate_PostLevel)
			{
				PeakBuf[index]=(begin+i)>>1;//左移一位，即刚好上升沿与下降沿与正阈值的交会点的中点，理论上为极值
				sta=0;
				if(PeakBuf[index]>Frame_Lth)//尖峰出现在下一帧
				{				
					return (index+1);
				}
				else
					index+=1;
			}
			i++;
			break;
		default:
			{
			sta=0;
			break;
			}
		}//end switch
	}//end while
	return index;
}
/********************************************************************
寻找符合条件的同步头
Deal_Lth:寻找同步头最大的处理长度
FrameLth：寻找同步头理论帧长度，比Deal_Lth小
 * *****************************************************************/
char GetSyn(unsigned short Deal_Lth,unsigned short  FrameLth)   
{
	register unsigned short cnt,n;
	unsigned short temp1;
	char SynFlag = 0;
	//INVERSE_TPn(5);
	//将ddr_buffer缓存中的数据读取Deal_Lth个字到Dbuf

    WrLineCount = ((((UPP->UPIS1) >> 16) & 0xffff) - 1);
    Par_DDR.WrIndex = (WrLineCount << 9);
    if(WrLineCount == 16384)
    {

	    UPP->UPID0 = (uint32_t)&ddr_buffer;  //add next DMA transfer(uint32_t)& (*(recva_buffer+(512*WrLineCount)))
		UPP->UPID1 = 0x40000400;   			   //100 lines 1024 bytes per line
		UPP->UPID2 = 0x00000400;   			   //1024 offset between lines
    	UPP->UPPCR |= 0x08;
    }


	if(Par_DDR.RdIndex<Par_DDR.WrIndex)
		memcpy(Dbuf,&ddr_buffer[Par_DDR.RdIndex],Deal_Lth*2);
	else
	{
		temp1=1024*1024*8-Par_DDR.RdIndex;
		if(temp1<Deal_Lth)
		{
			memcpy(Dbuf,&ddr_buffer[Par_DDR.RdIndex],temp1*2);
			memcpy(&Dbuf[temp1],&ddr_buffer[0],(Deal_Lth-temp1)*2);
		}
		else
			memcpy(Dbuf,&ddr_buffer[Par_DDR.RdIndex],Deal_Lth*2);
	}
		
	cnt=Getpeak( Deal_Lth,FrameLth,Var_Peak.Begin_Index,Var_Peak.Begin_I,Par_Syn.Slope,Par_Syn.NegLevel,Par_Syn.PostLevel);
	Var_Peak.Begin_Index=0;
	Var_Peak.Begin_I=0;
	if(cnt>0)
	{		
		for(n=0;n<cnt;n++)
		{
			if(	(LastPeak.PreWide>Par_Syn.Pre_Skew)&&
				((PeakBuf[n]-LastPeak.Index)<Par_Syn.SynP_Wide)&&
				((LastPeak.ADData^Dbuf[PeakBuf[n]])<0))				//找到满足条件的同步头
			{
				/*usb_buffer[usbcnt] = 0x3344;
				usbcnt++;
				usb_buffer[usbcnt] = cnt;
				usbcnt++;
				usb_buffer[usbcnt] = LastPeak.ADData;
				usbcnt++;
				usb_buffer[usbcnt] = LastPeak.Index;
				usbcnt++;
				usb_buffer[usbcnt] = LastPeak.PreWide;
				usbcnt++;
				usb_buffer[usbcnt] = PeakBuf[n];
				usbcnt++;*/
				SynFlag=1;
				Syn_Edge=LastPeak.ADData;
				break;
			}
			else 
			{
			    LastPeak.PreWide=PeakBuf[n]-LastPeak.Index;
				LastPeak.Index=PeakBuf[n];
				LastPeak.ADData=Dbuf[PeakBuf[n]];
				/*usb_buffer[usbcnt] = 0x1122;
				usbcnt++;
				usb_buffer[usbcnt] = LastPeak.ADData;
				usbcnt++;
				usb_buffer[usbcnt] = LastPeak.Index;
				usbcnt++;
				usb_buffer[usbcnt] = LastPeak.PreWide;
				usbcnt++;*/
				if(PeakBuf[n]>=1000)
				{
					Var_Peak.Begin_Index=1;
					Var_Peak.Begin_I=PeakBuf[n]-1000;
					break;
				}
			}
		}
	}
	return SynFlag;
}

char Cnt_Pulse(unsigned short CntLth,short MonitorLth,short Deal_Lth)
{
	register unsigned short n;
	short cnt;
	short FrameLth;
	char OverFlag;
	short temp1;
	OverFlag=0;
	unsigned short pulseinterval=0,nn=0;
		
	if(Var_CNT.SumCnt<(CntLth-1000))
	{
		FrameLth=1000;
		Var_CNT.SumCnt+=1000;
	}
	else
	{
		FrameLth=CntLth-Var_CNT.SumCnt;
		Var_CNT.SumCnt+=FrameLth;
	}

    WrLineCount = ((((UPP->UPIS1) >> 16) & 0xffff) - 1);
    Par_DDR.WrIndex = (WrLineCount << 9);
    if(WrLineCount == 16384)
    {

	    UPP->UPID0 = (uint32_t)&ddr_buffer;  //add next DMA transfer(uint32_t)& (*(recva_buffer+(512*WrLineCount)))
		UPP->UPID1 = 0x40000400;   			   //100 lines 1024 bytes per line
		UPP->UPID2 = 0x00000400;   			   //1024 offset between lines
    	UPP->UPPCR |= 0x08;
    }
	
	if(Par_DDR.RdIndex<Par_DDR.WrIndex)
	{
		memcpy(Dbuf,&ddr_buffer[Par_DDR.RdIndex],Deal_Lth*2);
	}
	else
	{
		temp1=1024*1024*8-Par_DDR.RdIndex;
		if(temp1<Deal_Lth)
		{
			memcpy(Dbuf,&ddr_buffer[Par_DDR.RdIndex],temp1*2);
			memcpy(&Dbuf[temp1],&ddr_buffer[0],(Deal_Lth-temp1)*2);
		}
		else
			memcpy(Dbuf,&ddr_buffer[Par_DDR.RdIndex],Deal_Lth*2);
	}			
	//SET1_TPn(6);
	if((usbpluseflag == 0) && (OsiFlag == 1) && (c_OsiParam.OpenOsiFlag == 1)  && (osiusbplusecnt==5))
	{
		if(((Var_CNT.MonitorCnt+200) <= MonitorLth))
		{
			//memcpy(&usb_plusebuffer[usbplusecnt],&Dbuf[0],1000*2);
			for(pulseinterval=0;pulseinterval<1000;)
			{
				usb_plusebuffer[usbplusecnt+nn] = Dbuf[pulseinterval];
				pulseinterval = pulseinterval+5;
				nn=nn+1;
			}
			
			
			usbplusecnt = usbplusecnt + 200;			
			Var_CNT.MonitorCnt+=200;
		}
		else
		{
			//memcpy(&usb_plusebuffer[usbplusecnt],&Dbuf[0],(MonitorLth-Var_CNT.MonitorCnt)*2);
			for(pulseinterval=0;pulseinterval<=(MonitorLth-Var_CNT.MonitorCnt)*5;)
			{
				usb_plusebuffer[usbplusecnt+nn] = Dbuf[pulseinterval];
				pulseinterval = pulseinterval+5;
				nn = nn + 1;
			}			
			
			usbplusecnt = usbplusecnt + (MonitorLth-Var_CNT.MonitorCnt);
			Var_CNT.MonitorCnt+=(MonitorLth-Var_CNT.MonitorCnt);
		}
		if(Var_CNT.MonitorCnt == MonitorLth)
		{
			usbpluseflag = 1;
			osiusbplusecnt=0;
		}
		
	}		
	//CLR_TPn(6);
	cnt=Getpeak( Deal_Lth,FrameLth, Var_Peak.Begin_Index, Var_Peak.Begin_I, Par_Cnt.Slop, Par_Cnt.NegLevel,  Par_Cnt.PostLevel);
	Var_Peak.Begin_Index=0;
	Var_Peak.Begin_I=0;
		for(n=0;n<cnt;n++)
		{
			if(PeakBuf[n]<FrameLth)
			{
				if(Dbuf[PeakBuf[n]]>0)
					Var_CNT.UpCnt+=1;
				else
					Var_CNT.DnCnt+=1;
			}
			else
			{
				Var_Peak.Begin_Index=1;
				Var_Peak.Begin_I=PeakBuf[n]-FrameLth;
				break;
			}
		}
		if(Var_CNT.SumCnt<CntLth)
			OverFlag=0;
		else
			OverFlag=1;	
	    return OverFlag;
}


void DealCBL(void)
{	
	register int temp1;
	switch(CblMainPro)
	{
		case CAPSYN:
			switch(CblSubPro)
			{
			case 0:
				Par_DDR.FrameLth=1000;						//子帧长度
				Par_DDR.DealLth=Par_Syn.SynP_Wide+1000;		//处理每个子数据帧预处理数据长度
				Par_DDR.FieldLth=Par_Syn.Frame_Lth*2;		//寻找同步头的范围 25600*2
				Par_DDR.BeginIndex=Par_DDR.RdIndex;			//ddr_buffer中寻找当前同步头的起始点
				Var_Peak.Begin_I=0;
				Var_Peak.Begin_Index=0;
				Repead_Cnt=0;
				PHeadCnt = 0;
				NHeadCnt = 0;
				HeadIndex = 0;
				CblSubPro=1;
				break;
			case 1:
				if(GetSyn(Par_DDR.DealLth,Par_DDR.FrameLth))  
				{
					if(LastPeak.ADData > 0)
					{
						PHeadCnt+=1;
						//if((NHeadCnt == 11) && (PHeadCnt == 1))  //八发八收
						if((NHeadCnt == 1) && (PHeadCnt == 1))     //	CBL
						{
							PHeadCnt = 0;
							NHeadCnt = 0;
							Repead_Cnt+=1;
						}
						else
						{
							NHeadCnt = 0;
							PHeadCnt = 0;
						}
					}
					else
					{
						NHeadCnt+=1;
					}
					/*usb_buffer[usbcnt] = 0xAA55;    //监测数据头
					usbcnt++;
					usb_buffer[usbcnt] = 0xF001;    //0XF501 其中F作为标识，5标识后面跟5个16bit数据，01标识寻找同步头阶段找到一个疑似同步头
					usbcnt++;
					usb_buffer[usbcnt] = PHeadCnt;
					usbcnt++;
					usb_buffer[usbcnt] = NHeadCnt;
					usbcnt++;
					usb_buffer[usbcnt] = Repead_Cnt;
					usbcnt++;
					usb_buffer[usbcnt] = LastPeak.ADData;
					usbcnt++;
					usb_buffer[usbcnt] = LastPeak.Index;
					usbcnt++;
					usb_buffer[usbcnt] = ((Par_DDR.RdIndex+LastPeak.Index) & 0X0000FFFF);
					usbcnt++;
					usb_buffer[usbcnt] = (((Par_DDR.RdIndex+LastPeak.Index)>>16) & 0X0000FFFF);
					usbcnt++;
					usb_buffer[usbcnt] = ((Par_Frame.Adjust) & 0X0000FFFF);
					usbcnt++;
					usb_buffer[usbcnt] = (((Par_Frame.Adjust)>>16) & 0X0000FFFF);
					usbcnt++;*/
					//INVERSE_TPn(0);
					if(Repead_Cnt>=State_Tab[Tab_Index][1])   //Tab_Index = 0;
					{		
						//INVERSE_TPn(1);
						/*usb_buffer[usbcnt] = 0xAA55;
						usbcnt++;
						usb_buffer[usbcnt] = 0xF002;    //标识连续找到同步头大于设定次数
						usbcnt++;*/
						Par_DDR.DealLth=0;
						if((Par_DDR.RdIndex+LastPeak.Index)>0x7fffff)
						{
							RdIndexCnt=RdIndexCnt+1;
						}
						Par_DDR.RdIndex=(Par_DDR.RdIndex+LastPeak.Index)&PAR_AND;//下一个处理区的起点时同步信号的第一个峰值点
						LastPeak.Index=-(LastPeak.PreWide-100);
						LastPeak.PreWide=0;
						Var_Peak.Begin_I=PeakBuf[1]-PeakBuf[0];	
						Var_Peak.Begin_Index=1;
						LastPeak.ADData=0;
						HeadIndex = 0;
                        /*if((Par_DDR.RdIndex+LastPeak.Index)>0x7fffff)
						{
							RdIndexCnt=RdIndexCnt+1;
						}					
						Par_DDR.RdIndex=(Par_DDR.RdIndex+LastPeak.Index)&PAR_AND;
						//Par_DDR.DealLth=Par_Syn.Frame_Lth-Par_Syn.Pre_Quiet;		//在下一个前静噪区的起点开始下一次检测 同步头
						Par_DDR.DealLth=Par_Syn.Frame_Lth-Par_Syn.Pre_Quiet+100;//我对程序理解，应该替代上面那行	
			            if((Par_DDR.RdIndex+Par_DDR.DealLth)>0x7fffff)
				        {
							RdIndexCnt=RdIndexCnt+1;
				    	}
						Par_DDR.RdIndex=(Par_DDR.RdIndex+Par_DDR.DealLth)&PAR_AND;
						LastPeak.Index=0;
						LastPeak.PreWide=0;
						Var_Peak.Begin_Index=0;
						Var_Peak.Begin_I=0;
						LastPeak.ADData=0;*/

                        //Par_Frame.Adjust=((Par_DDR.RdIndex+(RdIndexCnt-1)*8388608)%Par_Syn.Frame_Lth)-(Par_Syn.Pre_Quiet-100+50)-400;			
						//Par_Frame.Adjust=((Par_DDR.RdIndex+(RdIndexCnt-1)*8388608)%Par_Syn.Frame_Lth)-(Par_Syn.Pre_Quiet-100);
						Par_Frame.Adjust=((Par_DDR.RdIndex+(RdIndexCnt-1)*8388608)%Par_Syn.Frame_Lth)-(Par_Frame.SynWide-FHPeakToLSyncEdge);
						/*usb_buffer[usbcnt] = 0xAA55;
						usbcnt++;
						usb_buffer[usbcnt] = 0xF003;   //找到疑似同步头，但未满足连续找到设定同步头次数
						usbcnt++;
						usb_buffer[usbcnt] = (Par_Frame.Adjust & 0x0000ffff);
						usbcnt++;
						usb_buffer[usbcnt] = ((Par_Frame.Adjust>>16) & 0x0000ffff);
						usbcnt++;*/
						if(Par_Frame.Adjust < 0)
						{
							//Par_Frame.Adjust=Par_Syn.Frame_Lth-((Par_Syn.Pre_Quiet-100)-((Par_DDR.RdIndex+(RdIndexCnt-1)*8388608)%Par_Syn.Frame_Lth));
							Par_Frame.Adjust=Par_Syn.Frame_Lth-((Par_Frame.SynWide-FHPeakToLSyncEdge)-((Par_DDR.RdIndex+(RdIndexCnt-1)*8388608)%Par_Syn.Frame_Lth));
						}
						//Par_Frame.Adjust=25600-((Par_DDR.RdIndex+(RdIndexCnt-1)*8388608)%Par_Syn.Frame_Lth)-Par_Syn.Pre_Quiet+100;
						//Par_Frame.Adjust=25600-((Par_DDR.RdIndex+(RdIndexCnt-1)*8388608)%Par_Syn.Frame_Lth)-Par_Syn.Pre_Quiet+100;
						*(CS3_SET_ADJUST) = (Par_Frame.Adjust & 0x0000ffff);
						*(CS3_SET_ADJUST) = ((Par_Frame.Adjust>>16) & 0x0000ffff);
						/*usb_buffer[usbcnt] = 0xAA55;
						usbcnt++;
						usb_buffer[usbcnt] = 0xF004;   //找到疑似同步头，但未满足连续找到设定同步头次数
						usbcnt++;
						usb_buffer[usbcnt] = (Par_Frame.Adjust & 0x0000ffff);
						usbcnt++;
						usb_buffer[usbcnt] = ((Par_Frame.Adjust>>16) & 0x0000ffff);
						usbcnt++;*/
						Par_Frame.Adjust=0;
																												
						Tab_Index+=1;
						CblMainPro=State_Tab[Tab_Index][0];  //Tab_Index = 1
						CblSubPro=0;						
					}
					else
					{
						/*usb_buffer[usbcnt] = 0xAA55;
						usbcnt++;
						usb_buffer[usbcnt] = 0xF003;   //找到疑似同步头，但未满足连续找到设定同步头次数
						usbcnt++;*/
					    if((Par_DDR.RdIndex+LastPeak.Index)>0x7fffff)
						{
							RdIndexCnt=RdIndexCnt+1;
						}					
						Par_DDR.RdIndex=(Par_DDR.RdIndex+LastPeak.Index)&PAR_AND;
						Par_DDR.DealLth=Par_Syn.Frame_Lth-Par_Syn.Pre_Quiet;		//在下一个前静噪区的起点开始下一次检测 同步头
						//使用下面的代码替代上面那句，出现声波区域整体往同步头区域偏了100，导致同步头大部分在声波区域
						//Par_DDR.DealLth=Par_Syn.Frame_Lth-Par_Syn.Pre_Quiet+100;//我对程序理解，应该替代上面那行				
						CblSubPro=2;
					}
				}
				else
				{
					/*usb_buffer[usbcnt] = 0xAA55;
					usbcnt++;
					usb_buffer[usbcnt] = 0xF004;   //没有找到疑似同步头
					usbcnt++;*/
					if((Par_DDR.RdIndex+Par_DDR.FrameLth)>0x7fffff)
				    {
						RdIndexCnt=RdIndexCnt+1;
				    }				
					Par_DDR.RdIndex=(Par_DDR.RdIndex+Par_DDR.FrameLth)&PAR_AND; //
					LastPeak.Index-=1000;
				}
				if(((Par_DDR.RdIndex-Par_DDR.BeginIndex)&PAR_AND)>Par_DDR.FieldLth) //超出寻找同步头的范围（这个范围在变）的
				{
					/*usb_buffer[usbcnt] = 0xAA55;
					usbcnt++;
					usb_buffer[usbcnt] = 0xF005;   //没有找到疑似同步头，超出寻找同步头的范围 25600*2,疑似参数设置不对
					usbcnt++;*/
					Tab_Index=0;
					CblMainPro=State_Tab[Tab_Index][0];  //Tab_Index = 0
					CblSubPro=0;
					INVERSE_TPn(6);
				}	
			break;
			case 2:
			        if((Par_DDR.RdIndex+Par_DDR.DealLth)>0x7fffff)
				    {
						RdIndexCnt=RdIndexCnt+1;
				    }
					Par_DDR.RdIndex=(Par_DDR.RdIndex+Par_DDR.DealLth)&PAR_AND;
					Par_DDR.DealLth=Par_Syn.SynP_Wide+1000;
					Par_DDR.BeginIndex=Par_DDR.RdIndex;
					Par_DDR.FieldLth=Par_Syn.Pre_Quiet+Par_Syn.SynP_Wide;
					Par_DDR.FrameLth=1000;
				
					LastPeak.Index=0;
					LastPeak.PreWide=0;
					Var_Peak.Begin_Index=0;
					Var_Peak.Begin_I=0;
					LastPeak.ADData=0;
					CblSubPro=1;									
			break;
			}	
		break;
		case SYNFRAME:
			switch(CblSubPro)
			{
				case 0:
					if(HeadIndex == 0)
					{
						Par_DDR.DealLth=Par_Syn.SynP_Wide+1000;
						Par_DDR.BeginIndex=Par_DDR.RdIndex;
						Par_DDR.FieldLth=Par_Syn.Pre_Quiet+Par_Syn.SynP_Wide;
						Par_DDR.FrameLth=1000;
						//INVERSE_TPn(2);
						/*usb_buffer[usbcnt] = 0xAA55;
						usbcnt++;
						usb_buffer[usbcnt] = 0xF100;    //标识连续找到同步头大于设定次数
						usbcnt++;
						usb_buffer[usbcnt] = ((Par_DDR.RdIndex) & 0X0000FFFF);
						usbcnt++;
						usb_buffer[usbcnt] = (((Par_DDR.RdIndex)>>16) & 0X0000FFFF);
						usbcnt++;*/
						CblSubPro=1;
					}
					else
					{
						Par_DDR.DealLth=Par_Syn.Pre_Quiet-Pre_QuietToAllSync;
						CblSubPro=3;
					}
				break;
				case 1:
					if(GetSyn(Par_DDR.DealLth,Par_DDR.FrameLth))
					{										
						//if( ((LastPeak.ADData < 0) && (State_Tab[Tab_Index][1] == 0xffff))
						//    || ((LastPeak.ADData > 0) && (State_Tab[Tab_Index][1] == 1)) )
						if((LastPeak.ADData > 0) && (State_Tab[Tab_Index][1] == 1))
						{
							HeadIndex++;
							successnum++;
							/*usb_buffer[usbcnt] = 0xAA55;
							usbcnt++;
							usb_buffer[usbcnt] = 0xF101;    //找到大帧同步头
							usbcnt++;
							usb_buffer[usbcnt] = (successnum & 0X0000FFFF);
							usbcnt++;
							usb_buffer[usbcnt] = ((successnum>>16) & 0X0000FFFF);
							usbcnt++;
							usb_buffer[usbcnt] = State_Tab[Tab_Index][1];
							usbcnt++;
							usb_buffer[usbcnt] = LastPeak.ADData;
							usbcnt++;
							usb_buffer[usbcnt] = LastPeak.Index;
							usbcnt++;
							usb_buffer[usbcnt] = LastPeak.PreWide;
							usbcnt++;
							usb_buffer[usbcnt] = ((Par_DDR.RdIndex+LastPeak.Index) & 0X0000FFFF);
							usbcnt++;
							usb_buffer[usbcnt] = (((Par_DDR.RdIndex+LastPeak.Index)>>16) & 0X0000FFFF);
							usbcnt++;
							usb_buffer[usbcnt] = ((Par_Frame.Adjust) & 0X0000FFFF);
							usbcnt++;
							usb_buffer[usbcnt] = (((Par_Frame.Adjust)>>16) & 0X0000FFFF);
							usbcnt++;*/
							if(LastPeak.ADData > 0)
							{
								*(CS3_SET_SYN) = Par_Frame.SynWide;
								*(CS3_SET_SYN) = Par_Frame.SynChannel;
								*(CS3_SET_SYN) = Par_Frame.SnoicWide;
								*(CS3_SET_SYN) = Par_Frame.SnoicChannel;
								*(CS3_SET_SYN) = Par_Frame.PluseWide;
								*(CS3_SET_SYN) = Par_Frame.PulseChannel;
							}

							if((Par_DDR.RdIndex+LastPeak.Index)>0x7fffff)
						    {
								RdIndexCnt=RdIndexCnt+1;
						    }
							Par_DDR.RdIndex=(Par_DDR.RdIndex+LastPeak.Index)&PAR_AND;
												
							LastPeak.Index=0;						
							Par_DDR.DealLth=0;
							CblSubPro=0;
							Tab_Index+=1;
							CblMainPro=State_Tab[Tab_Index][0];  //Tab_Index = 2
						}
						else //程序如果执行这个else，则说明有问题，数据出现同相的尖峰，不应该出现的现象
						{
							/*usb_buffer[usbcnt] = 0xAA55;
							usbcnt++;
							usb_buffer[usbcnt] = 0xF102;    //找到同步头但不是大帧同步头
							usbcnt++;
							usb_buffer[usbcnt] = State_Tab[Tab_Index][1];
							usbcnt++;
							usb_buffer[usbcnt] = LastPeak.ADData;
							usbcnt++;
							usb_buffer[usbcnt] = LastPeak.Index;
							usbcnt++;
							usb_buffer[usbcnt] = LastPeak.PreWide;
							usbcnt++;
							usb_buffer[usbcnt] = ((Par_DDR.RdIndex+LastPeak.Index) & 0X0000FFFF);
							usbcnt++;
							usb_buffer[usbcnt] = (((Par_DDR.RdIndex+LastPeak.Index)>>16) & 0X0000FFFF);
							usbcnt++;
							usb_buffer[usbcnt] = ((Par_Frame.Adjust) & 0X0000FFFF);
							usbcnt++;
							usb_buffer[usbcnt] = (((Par_Frame.Adjust)>>16) & 0X0000FFFF);
							usbcnt++;*/

							if((Par_DDR.RdIndex+LastPeak.Index)>0x7fffff)
							{
								RdIndexCnt=RdIndexCnt+1;
							}
							Par_DDR.RdIndex=(Par_DDR.RdIndex+LastPeak.Index)&PAR_AND;
							LastPeak.Index=0;
							Par_DDR.DealLth=Par_Syn.Frame_Lth-Par_Syn.Pre_Quiet+Pre_QuietToAllSync;

							//INVERSE_TPn(4);
							CblSubPro=2;
						}
						//JointPosition=0;
						//这里FPGA程序应该有问题，因为没有区分正负，结果会出问题,当Par_Frame.Adjust为负数时，程序会出问题
						if(abs(Par_Frame.Adjust)>Par_Frame.ShiftCnt)
						{
							/*usb_buffer[usbcnt] = 0xAA55;
							usbcnt++;
							usb_buffer[usbcnt] = 0xF103;    //当前处理数据中未找到同步头
							usbcnt++;*/
							//发送Par_Frame.Adjust
							*(CS3_SET_ADJUST) = (Par_Frame.Adjust & 0x0000ffff);
						    *(CS3_SET_ADJUST) = ((Par_Frame.Adjust>>16) & 0x0000ffff);
						    //JointPosition = JointPosition - Par_Frame.Adjust;
						   					
							Par_Frame.Adjust=0;
							Par_Frame.Adjust = Par_Frame.Adjust + (LastPeak.PreWide-(Par_Syn.Pre_Quiet-Pre_QuietToAllSync));
						    //JointPosition = JointPosition - Par_Frame.Adjust;
						    					
						}
						else
						{
							/*usb_buffer[usbcnt] = 0xAA55;
							usbcnt++;
							usb_buffer[usbcnt] = 0xF104;    //当前处理数据中未找到同步头
							usbcnt++;*/
							Par_Frame.Adjust = Par_Frame.Adjust + (LastPeak.PreWide-(Par_Syn.Pre_Quiet-Pre_QuietToAllSync));
							//JointPosition = JointPosition - Par_Frame.Adjust;
						}
					}
					else
					{	
						/*usb_buffer[usbcnt] = 0xAA55;
						usbcnt++;
						usb_buffer[usbcnt] = 0xF105;    //当前处理数据中未找到同步头
						usbcnt++;*/
						if((Par_DDR.RdIndex+Par_DDR.FrameLth)>0x7fffff)
						{
							RdIndexCnt=RdIndexCnt+1;
						}
						Par_DDR.RdIndex=(Par_DDR.RdIndex+Par_DDR.FrameLth)&PAR_AND;
						LastPeak.Index-=Par_DDR.FrameLth;
					}
					if(((Par_DDR.RdIndex-Par_DDR.BeginIndex)&PAR_AND)>Par_DDR.FieldLth)
					{
						INVERSE_TPn(5);
						errornum++;
						/*usb_buffer[usbcnt] = 0xAA55;
						usbcnt++;
						usb_buffer[usbcnt] = 0xF106;    //超出同步头寻找区域，数据有问题，出错了
						usbcnt++;
						usb_buffer[usbcnt] = (errornum & 0X0000FFFF);
						usbcnt++;
						usb_buffer[usbcnt] = ((errornum>>16) & 0X0000FFFF);
						usbcnt++;*/
						//程序失步处理
						UPP->UPPCR &= ~(0x00000008);
						Initial();
					    UPP->UPPCR &= ~(0x00000010);
					    UPPCHA_init();
					    UPP->UPID0 = (uint32_t)&ddr_buffer;  //add next DMA transfer(uint32_t)& (*(recva_buffer+(512*WrLineCount)))
						UPP->UPID1 = 0x40000400;   			   //100 lines 1024 bytes per line
						UPP->UPID2 = 0x00000400;   			   //1024 offset between lines		
					    UPP->UPPCR |= 0x08;  			   //1024 offset between lines		
			    		*(CS3_SET_BLKLTH) = 512;	//upp长度 
			    		*(CS3_SET_BLKLTH) = 1;	 
			    		//usbcnt=0;
			    		usbplusecnt = 0;
			    		usbpluseflag=0;
			    		//sonicn=0;	
			    		//plusen=0;					
																		
						Tab_Index=0;
						CblMainPro=State_Tab[Tab_Index][0];
						CblSubPro=0;
					}	
				break;
				case 2:
				    if((Par_DDR.RdIndex+Par_DDR.DealLth)>0x7fffff)
				    {
						RdIndexCnt=RdIndexCnt+1;
					}
					Par_DDR.RdIndex=(Par_DDR.RdIndex+Par_DDR.DealLth)&PAR_AND;
					Par_DDR.DealLth=Par_Syn.SynP_Wide+1000;
					Par_DDR.BeginIndex=Par_DDR.RdIndex;
					Par_DDR.FieldLth=Par_Syn.Pre_Quiet+Par_Syn.SynP_Wide;
					Par_DDR.SumLth=Par_DDR.FieldLth;
					Par_DDR.FrameLth=1000;
					LastPeak.Index=0;
					LastPeak.PreWide=0;
					Var_Peak.Begin_Index=0;
					Var_Peak.Begin_I=0;
					LastPeak.ADData=0;
					CblSubPro=1;
				break;
				case 3:
					if((Par_DDR.RdIndex+Par_Syn.Pre_Quiet-Pre_QuietToAllSync)>0x7fffff)
				    {
						RdIndexCnt=RdIndexCnt+1;
				    }
					Par_DDR.RdIndex=(Par_DDR.RdIndex+Par_Syn.Pre_Quiet-Pre_QuietToAllSync)&PAR_AND;
					Tab_Index+=1;
					CblMainPro=State_Tab[Tab_Index][0];  //Tab_Index = 2
					CblSubPro=0;
					HeadIndex++;
					LastPeak.Index=0;
					Par_DDR.DealLth=0;
				break;
			}
		break;
		case SONIC:
			switch(CblSubPro)
			{
				case 0:	
					/*usb_buffer[usbcnt] = 0xAA55;
					usbcnt++;
					usb_buffer[usbcnt] = 0xF107;    //声波监测标识
					usbcnt++;*/
				    //INVERSE_TPn(5);
					Par_DDR.DealLth=State_Tab[Tab_Index][1]; //Tab_Index = 2
					//if(usbcnt == 0) //保证数据不重叠，usbcnt-512后存入数据位置和读数据sonicn×512位置不同
					//{
					CblSubPro=1;
					//}
				break;
				case 1:
					usb_buffer[usbcnt] = State_Tab[Tab_Index][2];
					usbcnt++;
					usb_buffer[usbcnt] = State_Tab[Tab_Index][1];
					usbcnt++;	
					//Par_DDR.RdIndex=Par_DDR.RdIndex-50; //该处加减可以将上传数据平移，使用该代码需要结合下面几行的加代码，是数据不至于混乱

				    WrLineCount = ((((UPP->UPIS1) >> 16) & 0xffff) - 1);
				    Par_DDR.WrIndex = (WrLineCount << 9);
				    if(WrLineCount == 16384)
				    {

					    UPP->UPID0 = (uint32_t)&ddr_buffer;  //add next DMA transfer(uint32_t)& (*(recva_buffer+(512*WrLineCount)))
						UPP->UPID1 = 0x40000400;   			   //100 lines 1024 bytes per line
						UPP->UPID2 = 0x00000400;   			   //1024 offset between lines
				    	UPP->UPPCR |= 0x08;
				    }



					if(Par_DDR.RdIndex<Par_DDR.WrIndex)
					{
						memcpy(&usb_buffer[usbcnt],&ddr_buffer[Par_DDR.RdIndex],Par_DDR.DealLth*2);
					}
					else
					{
						temp1=1024*1024*8-Par_DDR.RdIndex;
						if(temp1<Par_DDR.DealLth)
						{
							memcpy(&usb_buffer[usbcnt],&ddr_buffer[Par_DDR.RdIndex],temp1*2);
							memcpy(&usb_buffer[usbcnt+temp1],&ddr_buffer[0],(Par_DDR.DealLth-temp1)*2);
						}
						else
						{
							memcpy(&usb_buffer[usbcnt],&ddr_buffer[Par_DDR.RdIndex],Par_DDR.DealLth*2);
						}
					}
					//Par_DDR.RdIndex=Par_DDR.RdIndex+50;
					//对数据连接处进行拼接处理
					//JointPosition = JointPosition+52;
					//方法一 渐变					
					/*temp1=abs(usb_buffer[51]-usb_buffer[JointPosition]);
					for(i=52;i<JointPosition;i++)
					{
						if( (abs(usb_buffer[i]-usb_buffer[JointPosition])>temp1) && (JointFlag == 0) )
						{
							temp1 = abs(usb_buffer[i]-usb_buffer[JointPosition]);
							if(temp1 < 100)
							{
								JointFlag = 1;
								i=i-2;
							}
						}
						else
						{
							usb_buffer[i] =  usb_buffer[JointPosition];	
						}
					}*/
//					JointFlag = 0;
					//方法二 替换
					/*for(i=62;i<JointPosition;i++)
					{
						usb_buffer[i] = usb_buffer[JointPosition];
					}*/
					
					
					//方法三 前100个数据(2~101)是同步头，后1400个数据是声波
					/*for(i=102;i<JointPosition;i++)
					{
						usb_buffer[i] = usb_buffer[JointPosition];
					}*/
								
					usbcnt = usbcnt + State_Tab[Tab_Index][1];										
					Par_DDR.RdIndex=(Par_DDR.RdIndex+State_Tab[Tab_Index][1])&PAR_AND;
					Tab_Index+=1;
					CblMainPro=State_Tab[Tab_Index][0]; //Tab_Index = 3
					CblSubPro=0;	
					Par_DDR.DealLth=0;										
				break;
			}
		break;
		case IGNOR:
			switch(CblSubPro)
			{
				case 0:
					Par_DDR.DealLth=State_Tab[Tab_Index][1];
					/*usb_buffer[usbcnt] = 0xAA55;
					usbcnt++;
					usb_buffer[usbcnt] = 0xF00C;    //忽略监测
					usbcnt++;*/
					CblSubPro=1;
				break;
				case 1:
					Par_DDR.RdIndex=(Par_DDR.RdIndex+State_Tab[Tab_Index][1])&PAR_AND; //Tab_Index = 3
					Tab_Index+=1;
					CblMainPro=State_Tab[Tab_Index][0];
					CblSubPro=0;
					Par_DDR.DealLth=0;				
				break;
			}
		break;
		case CNT:
			switch(CblSubPro)
			{
				case 0:
					/*usb_buffer[usbcnt] = 0xAA55;
					usbcnt++;
					usb_buffer[usbcnt] = 0xF00C;
					usbcnt++;*/
					Par_DDR.BeginIndex=Par_DDR.RdIndex;
					Par_DDR.FieldLth=Par_Cnt.PulseWide+State_Tab[Tab_Index][1];  //Tab_Index = 4
					Par_DDR.DealLth=1000+Par_Cnt.PulseWide;
					Var_Peak.Begin_I=0;
					Var_Peak.Begin_Index=0;
					Var_CNT.SumCnt=0;
					CblSubPro=1;
					if(c_OsiParam.OpenOsiFlag == 1)
					{
						OsiFlag = 1;
						osiusbplusecnt = osiusbplusecnt+1; 
					}
					else
					{
						OsiFlag = 0;
					}					
					break;
				case 1:
					if(Cnt_Pulse(State_Tab[Tab_Index][1],State_Tab[Tab_Index][2],Par_DDR.DealLth))
						CblSubPro=2;
					else
						Par_DDR.RdIndex=(Par_DDR.RdIndex+1000)&PAR_AND;
					break;
				case 2:
				    usb_buffer[usbcnt] = State_Tab[Tab_Index][3];
					usbcnt++;
					usb_buffer[usbcnt] = 2;
					usbcnt++;
				    usb_buffer[usbcnt] = Var_CNT.UpCnt;
					usbcnt++;
					usb_buffer[usbcnt] = Var_CNT.DnCnt;
					usbcnt++;
					usb_buffer[usbcnt] = 0x7f0c;
					usbcnt++;
					usb_buffer[usbcnt] = 0x0002;
					usbcnt++;
					usb_buffer[usbcnt] = successnum;
					usbcnt++;
					usb_buffer[usbcnt] = errornum;
					usbcnt++;
					//usb_buffer[usbcnt] = HeadIndex;
					//usbcnt++;

				    						    
					Par_DDR.RdIndex=(Par_DDR.BeginIndex+State_Tab[Tab_Index][1])&PAR_AND;
				    Tab_Index+=1;
				    CblMainPro=State_Tab[Tab_Index][0];
				    CblSubPro=0;
					Var_CNT.DnCnt=0;
					Var_CNT.UpCnt=0;
					Var_CNT.MonitorCnt=0;
					Var_CNT.SumCnt=0;				    			   
					Par_DDR.DealLth=0;
					//usb_buffer[usbcnt] = 0x4444;
					//usbcnt++;

					LastPeak.Index=0;
					LastPeak.PreWide=0;
					Var_Peak.Begin_Index=0;
					Var_Peak.Begin_I=0;
					LastPeak.ADData=0;

					break;
			}
			break;
		case REPEAD:
			/*usb_buffer[usbcnt] = 0xAA55;
			usbcnt++;
			usb_buffer[usbcnt] = 0xF108;    //声波监测标识
			usbcnt++;*/
			HeadIndex = 0;
			Tab_Index=State_Tab[Tab_Index][1];
			CblMainPro=State_Tab[Tab_Index][0];
			CblSubPro=0;
			Par_DDR.DealLth=0;
			break;
		default:
			Tab_Index=0;
			CblMainPro=State_Tab[Tab_Index][0];
			CblSubPro=0;
			Par_DDR.DealLth=0;
			break;
	}
}
#endif 
