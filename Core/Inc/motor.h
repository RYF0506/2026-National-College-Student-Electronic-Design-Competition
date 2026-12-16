#ifndef __MOTOR_H
#define __MOTOR_H 

#include "main.h"
typedef struct {	
	  
//输入     
	int16_t target;		   // 串口速度
	uint32_t last_cmd;	   // 上次指令时间
//编码器	
	uint16_t enc_last;	   // 上次读数	 
	int32_t speed;		   // 当前速度
//PID	
	int32_t error;         // 当前误差
    int32_t integral;      // 积分累加
    int32_t last_error;    // 上次误差(D项用)
//输出	
	int32_t pwm;  	       // PID 输出 0~999		
	

} Motor_Struct;





#endif