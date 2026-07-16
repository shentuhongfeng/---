#ifndef MDECODE_H_
#define MDECODE_H_

#include <string.h>
#include <math.h>
#include"MemoryDef.h"

#define Type_2A		1
#define Type_2B		2
#define Type_3A		3
#define Type_3B		4
#define Type_4		5
#define Type_Head	6
#define Type_Byte0	7
#define Type_1L		8
#define Type_1H		9
#define Type_0H		10
#define Type_0L		11
#define Type_6		12

//标准L为20,因此实际使用时可以选择少9个点做界定,选择值可以根据波形尖峰质量来定，最大可以选择到5个点做界定
#define Time_1L		 11	
#define Time_2L		 31	
#define Time_3L		 51	
#define Time_4L		 71		
#define Time_5L		 91	
#define Time_6L		 111   
#define Time_6LUP	 111   
#define Time_7L		 131


//设定井下仪地址对应的数据处理方法,这里数组为16，则定了16种地址分别对应的数据处理方法，测试数据地址只有0～9，所以后面的值无效
//例：ToolEn[0]表示地址0的数据处理方法 1单通道仪器   2双通道仪器   3流量
//ToolEn[1]表示地址1的数据处理方法
unsigned short ToolEn[18]={0,3,1,1,1,1,1,1,1,1,2,2,2,2,0,0,0,0};
unsigned int savei = 0;
unsigned int save[100][2];
unsigned int Old[16];
unsigned short SendResult;
unsigned short Channel;

unsigned long int  p_MSbuf=0,p_MDbuf=0;
short Mdelsta=0;
short MDbuf[1024];
short MKbuf[1024];
short Mlastlth,Mlth,Mpp;
 
int NPlusCount=0,PPlusCount=0,PlusCount=0;
int OldNPlusCount=0,OldPPlusCount=0,OldPlusCount=0;
int NoPlusCount = 0;

int CurPoint1 = 0;
int CurPoint2 = 0;
int CurPoint3 = 0;
unsigned short Capture1Arry[512]={0};
unsigned short Capture2Arry[512]={0};
unsigned short Capture3Arry[512]={0};

short peak_buf[75];
short up_or_dn[75];
unsigned int Type = Type_Head;
unsigned int HeadCount;
unsigned int Result;
unsigned int Decode_i;
unsigned int Sump;
unsigned int LastTime;
unsigned short DecodeData[1024]={0};
unsigned int DecodeCount=0;
//unsigned short ChannelSelect = 3;  /////////////////////
unsigned short tcmode = 2;  ////////////////////////////
unsigned short workmode=1;  ///////////////////////////
unsigned short SetTCNum = 1000;
unsigned short startpn = 0;
unsigned int InternalTime=0;//上位机发送过来的时间间隔数，单位是ms
unsigned int ADDataCount=9174; //40ms  4.36us每个数据，则在规定的时间间隔中，需要处理的AD数据个数=InternalTime×100000/436
unsigned short TCCountData[64]={0};
unsigned short TCNum=0;

unsigned int OldTPlusCount=0,TempCount=0;
//峰值计数值：谷峰计数，顶峰计数，总峰值计数
unsigned int TempTcCount1=0,TempTcCount2=0,TempTcCount=0;
//0：找峰值时先找谷峰   5：找峰值时先找顶峰
short status=0; 
//自动增益参数
signed int DGCMAX=0,DGCMIN=0,DGCVAL=0;
unsigned int DGCFlag = 0;

short PeakCount(short samplelth,short samplegrid,short Bsta);
short Mdec_dword(void);
void MDec(void);
void DecodeDN(void)	;	//负脉冲解码-传输的是未做差的原始数据值
void DecodeUP(void) ;	//正脉冲解码
void DecodeDB(void)	;	//双边解码
void TCCount(void);     //暂时未用
extern void INVERSE_TPn(char n);

void DecodeDN(void)		//负脉冲解码
{
	unsigned short tempByte,tempdn1,tempdn2,tempdn3;
	CurPoint3 = 0;
	while(CurPoint3 < NPlusCount)
	{
		tempByte=Capture3Arry[CurPoint3];	
	 	CurPoint3++;
	 	switch(Type)
	 	{	
	 	case Type_Head:
	 		if(tempByte>Time_6L)
	 		{
	 			HeadCount+=1; 
	 			if(HeadCount>1)
	 			{
	 				if(tempByte>Time_7L)
				 	{
				 		Type=Type_3B;
				 		Result=1;
				 		Sump=1;
				 		Decode_i=1;
				 	}	
				 	else
				 	{	
				 		Type=Type_2A;
				 		Result=0;
				 		Sump=0;
				 		Decode_i=0;
				 	}			
				 	HeadCount=0;
				}	
			 }
			 else
			 {
			 	HeadCount=0;
			 	Decode_i=0;
			 	INVERSE_TPn(1);	
			 }	
	 		 break;	
		case Type_2A:
		case Type_3A:
			 if(tempByte>Time_4L)		
			 {
			 	Type=Type_Head;	
			  	if(Decode_i>15)
			  	{	
			  		if((Sump&1)!=0)
			  		{
			  			//fprintf(m_rFile,"\t\n");     /////////////////////////////////////////
			            //fprintf(m_rFile,"%08x\t",Result);/////////////////////////////////////////////
						DecodeData[DecodeCount] = Result;//////////////////
                        DecodeCount++;/////////////////////
                        INVERSE_TPn(0);
			  			tempdn1=(Result>>12)&0x0f;
			  			switch(ToolEn[tempdn1])
			  			{
			  			case 0:
			  				break;
			  			case 1:	//单通道仪器
					  		tempdn2=Result&0x0fff;
					  		SendResult=(tempdn2-Old[tempdn1])&0xfff;
					  		Channel=tempdn1;
					  		Old[tempdn1]=tempdn2;
					  				
					  		save[savei][0]=Channel;
					  		save[savei][1]=SendResult;
					  		savei++;
					  		if(savei>99)
					  			savei=0;
					  		//WTC_DECODE;	
					  		break;
                        case 2://双通道仪器
					  		SendResult=Result&0xfff;
					  		Channel=tempdn1;			  				
					  		save[savei][0]=Channel;
					  		save[savei][1]=SendResult;
					  		savei++;
					  		if(savei>99)
					  			savei=0;
					  		//WTC_DECODE;	
					  		break;
					  	case 3://流量
					  		tempdn2=Result&0x7ff;	
					  		tempdn3=(tempdn2-Old[tempdn1])&0x7ff;	
					  		tempdn3|=Result&0x0800;
					  		SendResult=tempdn3;
					  		Channel=tempdn1;
					  		Old[tempdn1]=tempdn2;		  				
					  		save[savei][0]=Channel;
					  		save[savei][1]=SendResult;
					  		savei++;
					  		if(savei>99)
					  			savei=0;
					  		//WTC_DECODE;	
					  		break;
			  			}
			  		}	
			  		else
			  		{
			  			INVERSE_TPn(2);
			  			INVERSE_TPn(1);	
			  		}
			  	    Decode_i=0;		
			  	    HeadCount=1;
			  	}
			 }			
			 else if(tempByte>Time_3L)
			 {
			 	Type=Type_3B;//0,1
			 	Result<<=2;
			 	//LastBit=(LastBit+1)&0x01;			 	
			 	Result+=1;
				Sump+=1;
				Decode_i+=2;
			 }
			 else if(tempByte>Time_2L)
			 {
			 	Type=Type_2A;
			 	Result<<=1;
			 	//Result+=LastBit;
			 	//Sump+=LastBit;
			 	Decode_i++;
			 }		 	
			 else
			 {
			 	Type=Type_Head;
			 	INVERSE_TPn(1);	
			 }			
			 break;
		case Type_2B:
		case Type_3B:
		case Type_4:
			if(tempByte>Time_6L)
			{
				Type=Type_Head;
				if(Decode_i>15)
				{	
					if((Sump&0x01)!=0)
					{
						//WTC_DECODE;
						DecodeData[DecodeCount] = Result;//////////////////
                        DecodeCount++;/////////////////////
						INVERSE_TPn(0);
						tempdn1=(Result>>12)&0x0f;
			  			switch(ToolEn[tempdn1])
			  			{
			  			case 0:
			  			break;
			  			case 1:	//单通道仪器
					  		tempdn2=Result&0x0fff;
					  		SendResult=(tempdn2-Old[tempdn1])&0xfff;
					  		Channel=tempdn1;
					  		Old[tempdn1]=tempdn2;
					  		save[savei][0]=Channel;
					  		save[savei][1]=SendResult;
					  		savei++;
					  		if(savei>99)
					  			savei=0;
					  		//WTC_DECODE;	
					  		break;
					  	case 2://双通道仪器
					  		SendResult=Result&0xfff;
					  		Channel=tempdn1;
					  		save[savei][0]=Channel;
					  		save[savei][1]=SendResult;
					  		savei++;
					  		if(savei>99)
					  			savei=0;
					  		//WTC_DECODE;	
					  		break;
					  	case 3://流量
					  		tempdn2=Result&0x7ff;	
					  		tempdn3=(tempdn2-Old[tempdn1])&0x7ff;	
					  		tempdn3|=Result&0x0800;
					  		SendResult=tempdn3;
					  		Channel=tempdn1;
					  		Old[tempdn1]=tempdn2;			  				
					  		save[savei][0]=Channel;
					  		save[savei][1]=SendResult;
					  		savei++;
					  		if(savei>99)
					  			savei=0;
					  		//WTC_DECODE;	
					  		break;
			  				}
			  			}
			  			else
			  			{
			  				INVERSE_TPn(2);
			  				INVERSE_TPn(1);	
			  			}	
						Decode_i=0;
						HeadCount=1;
					}
				}		
				else if(tempByte>Time_4L)//0,1
				{
					Type=Type_4;	
					Result<<=2;
					//Result+=(LastBit+1)&0x01;
					//Result<<=1;
					//Result+=LastBit;
					Result+=1;
					Sump+=1;			//
					Decode_i+=2;
				 }
				else if(tempByte>Time_3L)
				{
					Type=Type_3A;
					//LastBit=(LastBit+1)&0x01;
					Result<<=1;
					//Result+=LastBit;
					//Sump+=LastBit;		//
					Decode_i+=1;
				}
				else if(tempByte>Time_2L)
				{
					Type=Type_2B;
					Result<<=1;
					//Result+=LastBit;
					Result+=1;
					//Sump+=LastBit;		//
					Sump+=1;		//
					Decode_i+=1;
				}
				else
				{
					Type=Type_Head;
					INVERSE_TPn(1);	
				}
				break;
			default: 
				INVERSE_TPn(1);	
				Type=Type_Head;
				Decode_i=0;	
			break;
	}
	if(Decode_i	>16)
	{		
		Type=Type_Head;
		Sump-=Result&1;
		if((Sump&1)!=(Result&1))
		{
			Result>>=1;
			//WTC_DECODE;
			///////////////////////
			DecodeData[DecodeCount] = Result;//////////////////
            DecodeCount++;/////////////////////
			INVERSE_TPn(0);
			tempdn1=(Result>>12)&0x0f;
			switch(ToolEn[tempdn1])
			 {
			 case 0:
				 break;
			 case 1:	//单通道仪器
				tempdn2=Result&0x0fff;
				SendResult=(tempdn2-Old[tempdn1])&0xfff;
				Channel=tempdn1;
				Old[tempdn1]=tempdn2;
		  				
				save[savei][0]=Channel;
				save[savei][1]=SendResult;
				savei++;
				if(savei>99)
					savei=0;
				//WTC_DECODE;	
				break;
			case 2://双通道仪器
				SendResult=Result&0xfff;
				Channel=tempdn1;
				
				save[savei][0]=Channel;
				save[savei][1]=SendResult;
				savei++;
				if(savei>99)
					savei=0;
				//WTC_DECODE;	
			break;
			case 3://流量
				tempdn2=Result&0x7ff;	
				tempdn3=(tempdn2-Old[tempdn1])&0x7ff;	
				tempdn3|=Result&0x0800;
				SendResult=tempdn3;
				Channel=tempdn1;
				Old[tempdn1]=tempdn2;
				
				save[savei][0]=Channel;
				save[savei][1]=SendResult;
				savei++;
				if(savei>99)
					savei=0;
				//WTC_DECODE;	
			break;
			}
			//////////////////////////
		}
		else
		{
			INVERSE_TPn(2);
			INVERSE_TPn(1);	
		}		
		Decode_i=0;
	}	
  }	
}


void DecodeUP(void)		//正脉冲解码
{
 unsigned int tempByte1,tempup1,tempup2,tempup3;
 unsigned int i=0,j=0;
 CurPoint1 = 0;
 while(CurPoint1 < PPlusCount)
 {
	 tempByte1=Capture1Arry[CurPoint1]; 	
	 CurPoint1++;
	 switch(Type)
	 { 	
	   case Type_Head:
	 		if(tempByte1>Time_6LUP)
	 		{
	 			Type=Type_Byte0;	 			
	 		}
	 		else
	 		{
	 			INVERSE_TPn(1);
	 		}	
	 		break;
	   case Type_Byte0:
	 		if(tempByte1>Time_6LUP)
	 		{
	 			Type=Type_4;//1,0	
	 			Result=2;
	 			Sump=1;
	 			Decode_i=2;
	 		}	
	 		else if(tempByte1>Time_5L)
	 		{
	 			Type=Type_3A;//1
	 			Result=1;
	 			Sump=1;
	 			Decode_i=1;
	 		}
	 		else if(tempByte1>Time_4L)
	 		{
	 			Type=Type_2B;//0
	 			Result=0;
	 			Decode_i=1;
	 			Sump=0;
	 		}
	 		else
	 		{
	 			Type=Type_Head;
	 			Decode_i=0;
	 			INVERSE_TPn(1);
	 		}	
	 		break;		
		case Type_2A:
		case Type_3A:
			 if(tempByte1>Time_6L)		
			  {
			  	Type=Type_Byte0;			//P=0
			  	if(Decode_i>15)
			  	{	
			  		if((Sump&1)==0)
			  		{    
			  		  	tempup1=(Result>>12)&0x0f;
			  		  	INVERSE_TPn(0);
						if(tempup1 == 0)
						{
							//数据发送并写块结束标记
							for(i=0;i<savei;i++)
							{
								for(j=0;j<2;j++)
								{
									//端口地址 = save[i][j];
									DecodeData[DecodeCount] = save[i][j];
		                            DecodeCount++;
								}							
							}
							//块结束标记pktend =0;
							savei=0;
						}
						switch(ToolEn[tempup1])
						{
						 case 0:
							 break;
						 case 1:	//单通道仪器
							tempup2=Result&0x0fff;
							SendResult=(tempup2-Old[tempup1])&0xfff;
							Channel=tempup1;
							Old[tempup1]=tempup2;				  				
							save[savei][0]=Channel;
							save[savei][1]=SendResult;
							savei++;

						break;
						case 2://双通道仪器
							SendResult=Result&0xfff;
							Channel=tempup1;
							save[savei][0]=Channel;
							save[savei][1]=SendResult;
							savei++;

						break;
						case 3://流量
							tempup2=Result&0x7ff;	
							tempup3=(tempup2-Old[tempup1])&0x7ff;	
							tempup3|=Result&0x0800;
							SendResult=tempup3;
							Channel=tempup1;
							Old[tempup1]=tempup2;
							
							save[savei][0]=Channel;
							save[savei][1]=SendResult;
							savei++;

						break;
						}
			  				///////////////////////////
			  		}
			  		else
			  		{
			  			INVERSE_TPn(2);
			  			INVERSE_TPn(1);	
			  		}		
			  	}
			  	Decode_i=0;
			  }			
			 else if(tempByte1>Time_4L)
			 {
			 	Type=Type_Head;
			 	Decode_i=0;
			 }
			 else if(tempByte1>Time_3L)
			 {
				Type=Type_3B;//1,0
				Result<<=2;
				Result+=2;
				Sump+=1;
				Decode_i+=2;
			 }
			 else if(tempByte1>Time_2L)
			{
				Type=Type_2A;//1
				Result<<=1;
				Result+=1;
				Sump+=1;
				Decode_i++;
			}		 	
			 else
			{
				INVERSE_TPn(1);	
				Type=Type_Head;			
				Decode_i=0;
			}	
			break;
		case Type_2B:
		case Type_3B:
		case Type_4:
			if(tempByte1>Time_6L)
			{
				Type=Type_Byte0;
				if(Decode_i>15)
				{	
					if((Sump&0x01)==0)
					{
						INVERSE_TPn(0);
			  		  	tempup1=(Result>>12)&0x0f;
						if(tempup1 == 0)
						{
							//数据发送并写块结束标记
							for(i=0;i<savei;i++)
							{
								for(j=0;j<2;j++)
								{
									//端口地址 = save[i][j];
									DecodeData[DecodeCount] = save[i][j];
		                            DecodeCount++;
								}							
							}
							//块结束标记pktend =0;
							savei=0;
						}
						switch(ToolEn[tempup1])
						{
						 case 0:
							 break;
						 case 1:	//单通道仪器
							tempup2=Result&0x0fff;
							SendResult=(tempup2-Old[tempup1])&0xfff;
							Channel=tempup1;
							Old[tempup1]=tempup2;
					  				
							save[savei][0]=Channel;
							save[savei][1]=SendResult;
							savei++;
	
						break;
						case 2://双通道仪器
							SendResult=Result&0xfff;
							Channel=tempup1;
							
							save[savei][0]=Channel;
							save[savei][1]=SendResult;
							savei++;
								
						break;
						case 3://流量
							tempup2=Result&0x7ff;	
							tempup3=(tempup2-Old[tempup1])&0x7ff;	
							tempup3|=Result&0x0800;
							SendResult=tempup3;
							Channel=tempup1;
							Old[tempup1]=tempup2;
							
							save[savei][0]=Channel;
							save[savei][1]=SendResult;
							savei++;

						break;
						}					
					}
					else
					{
						INVERSE_TPn(2);
						INVERSE_TPn(1);	
					}	
					Decode_i=0;
				}
			}		
			else if(tempByte1>Time_4L)//1,0
			{
				Type=Type_4;	
				Result<<=2;
				Result+=2;
				Sump+=1;			
				Decode_i+=2;
			 }
			else if(tempByte1>Time_3L)
			{
				Type=Type_3A;		//1
				Result<<=1;
				Result+=1;
				Sump+=1;		
				Decode_i+=1;
			}
			else if(tempByte1>Time_2L)
			{
				Type=Type_2B;	//0
				Result<<=1;
				Decode_i+=1;
			}
			else
			{
				INVERSE_TPn(1);	
				Type=Type_Head;
			}
			break;
			default: 
			    INVERSE_TPn(1);	
				Type=Type_Head;
				Decode_i=0;
				
	}
	if(Decode_i	>16)
	{
		
		Type=Type_Head;
		Sump-=Result&1;
		if((Sump&1)!=(Result&1))
		{
			INVERSE_TPn(0);
			Result>>=1;
			tempup1=(Result>>12)&0x0f;
			if(tempup1 == 0)
			{
				//数据发送并写块结束标记
				for(i=0;i<savei;i++)
				{
					for(j=0;j<2;j++)
					{
						//端口地址 = save[i][j];
						DecodeData[DecodeCount] = save[i][j];
		                DecodeCount++;
					}							
				}
				//块结束标记pktend =0;
				savei=0;
			}			
			switch(ToolEn[tempup1])
			{
			case 0:
				break;
			case 1:	//单通道仪器
				tempup2=Result&0x0fff;
				SendResult=(tempup2-Old[tempup1])&0xfff;
				Channel=tempup1;
				Old[tempup1]=tempup2;
	  				
				save[savei][0]=Channel;
				save[savei][1]=SendResult;
				savei++;

			break;
			case 2://双通道仪器
				SendResult=Result&0xfff;
				Channel=tempup1;
				
				save[savei][0]=Channel;
				save[savei][1]=SendResult;
				savei++;

			break;
			case 3://流量
				tempup2=Result&0x7ff;	
				tempup3=(tempup2-Old[tempup1])&0x7ff;	
				tempup3|=Result&0x0800;
				SendResult=tempup3;
				Channel=tempup1;
				Old[tempup1]=tempup2;
				
				save[savei][0]=Channel;
				save[savei][1]=SendResult;
				savei++;

			break;
			}
		}
		else
		{
			INVERSE_TPn(2);
			INVERSE_TPn(1);	
		}		
		Decode_i=0;
	}	
  }	
}


void DecodeDB(void)		//双边解码
{
 unsigned int tempByte2,tempdb1,tempdb2,tempdb3;
 unsigned int i=0,j=0;
 CurPoint2 = 0;
 while(CurPoint2 < PlusCount)
 {
	 tempByte2=Capture2Arry[CurPoint2]; 	
	 CurPoint2++;
	 switch(Type)
	 {
	 	case Type_Head:
	 		if(tempByte2>Time_3L)
	 		{
	 			HeadCount++;
	 			if(HeadCount>2)
	 			{
	 				Type=Type_Byte0;
	 				HeadCount=0;
	 				LastTime=tempByte2;
	 			}
	 		}
	 		else 
	 		{
	 			HeadCount=0;
	 		}	
	 		break;
	 	case Type_Byte0:
	 		if(tempByte2>Time_3L)
	 		{
	 			INVERSE_TPn(1);	
	 			Type=Type_Head;
	 			HeadCount=1;
	 		}
	 		else if(LastTime>Time_4L)
	 		{
	 			if(tempByte2>Time_2L)
	 			{
	 				Result=2;
	 				Sump=1;
	 				Decode_i=2;
	 				Type=Type_0H;
	 			}
	 			else//if(tempByte2>Time_1L)
	 			{
	 				Result=1;
	 				Sump=1;
	 				Decode_i=1;
	 				Type=Type_1H;		
	 			}
	 		}	
	 		else
	 		{
	 			if(tempByte2>Time_2L)
	 			{
	 				INVERSE_TPn(1);	
	 				Type=Type_Head;
	 				HeadCount=0;			
	 			}
	 			else //tempByte2>Time1L
	 			{
	 				Result=0;
	 				Sump=0;
	 				Decode_i=1;
	 				Type=Type_0H;	
	 			}	
	 		}
	 		break;
	 	case Type_0L:
	 		if(tempByte2>Time_2L)
	 		{
	 			INVERSE_TPn(1);	
	 			Type=Type_Head;
	 			Decode_i=0;
	 		}	
	 		else
	 		{
	 			Result<<=1;
	 			Decode_i+=1;
	 			Type=Type_0H;
	 		}	
	 		break;
	 	case Type_0H:
	 		if(tempByte2>Time_3L)
	 		{
	 			INVERSE_TPn(1);	
	 			Type=Type_Head;
	 			HeadCount=1;
	 		}	
	 		else if(tempByte2>Time_2L)
	 		{
	 			Result<<=1;
	 			Result+=1;
	 			Sump+=1;
	 			Decode_i+=1;
	 			Type=Type_1L;
	 		}	
	 		else
	 			Type=Type_0L;
	 		break;
	 	case Type_1H:
	 		if(tempByte2>Time_2L)
	 		{
	 			INVERSE_TPn(1);	
	 			Type=Type_Head;
	 			Decode_i=0;
	 		}	
	 		else
	 		{
	 			Type=Type_1L;
	 			Result<<=1;
	 			Result+=1;
	 			Sump+=1;
	 			Decode_i+=1;
	 		}	
	 		break;
	 	case Type_1L:
	 		if(tempByte2>Time_3L)
	 		{
	 			INVERSE_TPn(1);	
	 			Type=Type_Head;
	 			HeadCount=1;
	 		}	
	 		else if(tempByte2>Time_2L)
	 		{
	 			Result<<=1;
	 			Decode_i+=1;
	 			Type=Type_0H;
	 		}	
	 		else
	 			Type=Type_1H;
	 		break;
	 		
	 }
	 if(Decode_i>16)
	 {
	 	Sump=Sump-Result&1;
	 	if((Sump&1)!=(Result&1))
	 	{
	 		INVERSE_TPn(0);
	 		Result>>=1;
			tempdb1=(Result>>12)&0x0f;
			if(tempdb1 == 0)
			{
				//数据发送并写块结束标记
				for(i=0;i<savei;i++)
				{
					for(j=0;j<2;j++)
					{
						//端口地址 = save[i][j];
						DecodeData[DecodeCount] = save[i][j];
		                DecodeCount++;
					}							
				}
				//块结束标记pktend =0;
				savei=0;
			}			
			switch(ToolEn[tempdb1])
			{
				case 0:
					break;
				case 1:	//单通道仪器
					tempdb2=Result&0x0fff;
					SendResult=(tempdb2-Old[tempdb1])&0xfff;
					Channel=tempdb1;
					Old[tempdb1]=tempdb2;
					  				
					save[savei][0]=Channel;
					save[savei][1]=SendResult;
					savei++;

					break;
				case 2://双通道仪器
					SendResult=Result&0xfff;
					Channel=tempdb1;
					
					save[savei][0]=Channel;
					save[savei][1]=SendResult;
					savei++;

					break;
				case 3://流量
					tempdb2=Result&0x7ff;	
					tempdb3=(tempdb2-Old[tempdb1])&0x7ff;	
					tempdb3|=Result&0x0800;
					SendResult=tempdb3;
					Channel=tempdb1;
					Old[tempdb1]=tempdb2;
					
					save[savei][0]=Channel;
					save[savei][1]=SendResult;
					savei++;
	
					break;
			}
	 	}
	 	else
	 	{
	 		INVERSE_TPn(2);
	 		INVERSE_TPn(1);	
	 	}
	 	Type=Type_Head;
	 	Decode_i=0;
	 }		
 }	 

} 


void TCCount()
{


}


short Mdec_dword()
{
	PeakCount(1024,10,status);
	switch(workmode)
	{
		case 0:
			break;
		case 1:
			DecodeDN();
			break;
		case 2:
			DecodeUP();
			break;
		case 3:		    
			DecodeDB();
			break;
		case 4:
			TCCount();

	}
	return 0;
}


void MDec()
{
	if((10485760-p_MSbuf)>1024)
	{	
		switch(Mdelsta)
		{
		case 0:
			memcpy(MDbuf,&ddr_buffer[p_MSbuf],1024*2);
			Mdelsta=1;		
		break;
		case 1:
			Mdec_dword();
			Mdelsta = 0 ;
		break;
		case 2:
			memcpy(&MDbuf[p_MDbuf],&ddr_buffer[p_MSbuf],(1024-Mlth)*2);
			Mdelsta=3;
		break;
		case 3:
		    Mdec_dword();
			if(p_MSbuf<Mlth)
			{
				Mlastlth=Mlth-p_MSbuf;
				memcpy(MDbuf,&MDbuf[p_MSbuf],Mlastlth*2);
				memcpy(&MDbuf[Mlastlth],&ddr_buffer[0],(1024-Mlastlth)*2);
				p_MSbuf=-Mlastlth;
				Mdelsta = 1 ;	
			}
			else
			{	
				p_MSbuf=p_MSbuf-Mlth;
				Mdelsta = 0 ;
			}
			break;
		}
	}
	else
	{
		Mlth=10485760-p_MSbuf;
		memcpy(MDbuf,&ddr_buffer[p_MSbuf],Mlth*2);
		p_MDbuf=Mlth;		
		Mdelsta=2;
		//NCount = NCount - 1;
		p_MSbuf=0;
		//connectflag= 1;
	}
}

short PeakCount(short samplelth,short samplegrid,short Bsta)
{
	register short i,sta,upcnt,dncnt,begin,end,index,min,max,n;
	for(i=0;i<(samplelth-3);i++)
		MKbuf[i]=(MDbuf[i+3]-MDbuf[i]);
	i=0;
	sta=Bsta;
	begin=0;
	index=0;
	end=0;
	upcnt=0;
	dncnt=0;
	while(i<(samplelth-3))
	{	
		if(workmode ==4)
		{
			switch(ToolEn[16])//正脉冲通道
			{
				case 0:
					break;
				case 1:
					if((TempCount) == ADDataCount)
					{
						TCCountData[TCNum] = 0x10;
						TCNum++;
						TCCountData[TCNum] = TempTcCount1;
						TempCount=0;
						TCNum++;
						TempTcCount1 = 0;	
					}
					break;
				case 2:
					{
						if(TempTcCount1 == SetTCNum)
						{
							TCCountData[TCNum] = 0x10;
							TCNum++;
							TCCountData[TCNum] = TempCount;
							TempCount=0;
					        TCNum++;
					        TempTcCount1 = 0;
						}
					}	
					break;
			}		
			switch(ToolEn[17])//负脉冲通道
			{
				case 0:
					break;
				case 1:
					if((TempCount) == ADDataCount)
					{
						TCCountData[TCNum] = 0x11;
						TCNum++;
						TCCountData[TCNum] = TempTcCount2;
						TempCount=0;
						TCNum++;
						TempTcCount2 = 0;	
					}
					break;
				case 2:
					if(TempTcCount2 == SetTCNum)
					{
						TCCountData[TCNum] = 0x11;
						TCNum++;
						TCCountData[TCNum] = TempCount;
						TempCount=0;
					    TCNum++;
					    TempTcCount2 = 0;
					}	
					break;
			}
		}
		unsigned short DCnt=1;
		switch(sta)
		{
		case 0:					//负峰的下降沿
			if(MKbuf[i]<-c_DecodeParam.Slop)
				dncnt+=1;
			else
				dncnt=0;
			if(dncnt>DCnt)
			{
				begin=i;
				sta=1;
				dncnt=0;
			}
			i++;
			TempCount++;
			break;
		case 5:					//负峰的上升沿
			if(MKbuf[i]>c_DecodeParam.Slop)
				upcnt+=1;
			else
				upcnt=0;
			if(upcnt>DCnt)
			{
				begin=i;
				sta=3;
				upcnt=0;
			}
			i++;
			TempCount++;
			break;
		case 1:					//负峰的上升沿
			if(MKbuf[i]>c_DecodeParam.Slop)
				upcnt+=1;
			else
				upcnt=0;
			if(upcnt>DCnt)
			{
				end=i-1;
				sta=2;
				upcnt=0;
			}
			i++;
			TempCount++;
			break;
		case 2:				//负峰的最小值点		
			min=MDbuf[begin];
			up_or_dn[index]=-1;
			peak_buf[index]=begin;
			for(n=begin+1;n<end;n++)
			{
				if(MDbuf[n]<min)
				{
					min=MDbuf[n];
					peak_buf[index]=n;
				}
			}
			DGCMIN = min;
			if(min > -2000) //负峰的幅度不符合标准，该值不是峰值，或者是毛刺干扰
			{
				
			}
			else
			{
				index+=1;
				TempTcCount++;
				//startpn=1;
				status = 5;
				TempTcCount1++;
			}		
			begin=end+DCnt;
			sta=3;
			break;
		case 3:				//正峰的下降沿
			if(MKbuf[i]<-c_DecodeParam.Slop)
				dncnt+=1;
			else
				dncnt=0;
			if(dncnt>DCnt)
			{
				end=i-1;
				sta=4;
				dncnt=0;
			}
			i++;
			TempCount++;
			break;
		case 4:
			max=MDbuf[begin];	//正峰的最大值
			up_or_dn[index]=1;
			peak_buf[index]=begin;
			for(n=begin+1;n<end;n++)
			{
				if(max<MDbuf[n])
				{
					max=MDbuf[n];
					peak_buf[index]=n;
				}
			}
			DGCMAX = max;
			if(max < 2000) //正峰的幅度不符合标准，该值不是峰值，或者是毛刺干扰
			{
				
			}
			else
			{
				index+=1;
				TempTcCount++;
				status = 0;
				TempTcCount2++;
			}
			begin=end+DCnt;
			sta=1;
			break;
		}
	}
	if(index>0)
	{
		if( (DGCMAX > 7536) || (DGCFlag == 1) || (abs(DGCMIN) > 7536) ) //最大值大于2.3V开始调整,调整最大值到2V
		{
			DGCFlag = 1;
			if( (DGCMAX < 6554) && (abs(DGCMIN) < 6554) )
			{
				DGCFlag = 0;
			}
			if(DGCFlag == 1)
			{ 
				if(FDGCVAL[2] > 2)
				{
					FDGCVAL[2] = FDGCVAL[2] - 2;
				}
				I2C_write(I2C0, FDGCVAL[0], &FDGCVAL[1], 2);	
			}
		}	
		if( (DGCMAX < 4914) || (DGCFlag == 2) || (abs(DGCMIN) < 4914) ) //最大值小于1.5V开始调整，调整最大值到2V
		{
			DGCFlag = 2;
			if( (DGCMAX > 6554) && (abs(DGCMIN) > 6554) )
			{
				DGCFlag = 0;
			}
			if(DGCFlag == 2)
			{
				if(FDGCVAL[2] < 253)
				{
					FDGCVAL[2] = FDGCVAL[2] +  2;
				}
				I2C_write(I2C0, FDGCVAL[0], &FDGCVAL[1], 2);
			}		
		}
	}

	NPlusCount = 0;
	PPlusCount = 0;
	PlusCount = 0;
//	TPlusCount = 0;
	//负脉冲间隔点数	
	for(n=0;n<index;n++)
	{
		switch(workmode)
		{
			case 1:
				if(up_or_dn[n] == -1)
				{		
					if(n<2)
					{
						Capture3Arry[NPlusCount]= peak_buf[n];
					}
					else
					{
						Capture3Arry[NPlusCount]= peak_buf[n]-peak_buf[n-2];
					}
					OldNPlusCount = peak_buf[n];
					NPlusCount++;
				}
				break;
			case 2:
				if(up_or_dn[n] == 1)
				{
					if(n<2)
					{
						Capture1Arry[PPlusCount]= peak_buf[n];
					}
					else
					{
						Capture1Arry[PPlusCount]= peak_buf[n]-peak_buf[n-2];
					}
					OldPPlusCount = peak_buf[n];
					PPlusCount++;
				}
				break;
			case 3:
				if( (up_or_dn[n] == 1) || (up_or_dn[n] == -1))
				{
					if(n<1)
					{
						Capture2Arry[PlusCount]= peak_buf[n];
					}
					else
					{
						Capture2Arry[PlusCount]= peak_buf[n]-peak_buf[n-1];
					}
					OldPlusCount = peak_buf[n];
					PlusCount++;
				}
				break;
		}

	}


	switch(workmode)
	{
		case 1:
			p_MSbuf = p_MSbuf + OldNPlusCount;	
			break;
		case 2:
			p_MSbuf = p_MSbuf + OldPPlusCount;	
			break;
		case 3:
			p_MSbuf = p_MSbuf + OldPlusCount;	
			break;
		case 4:
			TempCount = TempCount - (1024 - (peak_buf[index-1]))+3;
			OldTPlusCount = peak_buf[index-1];
			p_MSbuf = p_MSbuf + OldTPlusCount;
			for(i=0;i<TCNum;i++)
			{
				DecodeData[DecodeCount] = TCCountData[i];
				DecodeCount++;
			}
			TCNum=0;
			break;
	}
	
	//整帧数据都没有检测到脉冲信号	
	if(index==0)
	{
		p_MSbuf = p_MSbuf + samplelth;
	}
	return index; //返回找到多少个数据脉冲点
}


#endif /*MDECODE_H_*/


