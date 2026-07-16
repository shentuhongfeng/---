#ifndef ADACQUISITION_H_
#define ADACQUISITION_H_


void ADAcquisition(void);
void EDMA_init(unsigned int baseAdd,unsigned int queNum);
unsigned int EDMAVersionGet(void);
void SetupINTCInt(void);


#endif /*ADACQUISITION_H_*/
