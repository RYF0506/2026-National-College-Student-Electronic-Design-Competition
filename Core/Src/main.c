/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include "bsp_oled.h"
#include <stdlib.h>
#include "74hc595.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
// =================== 参数区 ===================
// 速度环
#define KP_L     0.5f
#define KI_L     0.03f
#define KD_L     0.001f
#define KP_R     0.5f
#define KI_R     0.03f
#define KD_R     0.001f
#define K_ENC_L  3.8f
#define K_ENC_R  3.75f
// 停车
#define STOP_CNT    3
#define BRAKE_TICKS 8
// Ball PID - deadzone + linear gain
#define BALL_DEAD    15.0f
#define BALL_KP0      8.0f
#define BALL_KV0      2.0f
#define BALL_KP_SLP  0.25f
#define BALL_KV_SLP  0.10f
#define BALL_KP_MAX  15.0f
#define BALL_KV_MAX  5.0f
#define BALL_PREDICT 0.10f
#define STEP_MAX     600
#define STEP_SPD_MIN 500
#define STEP_SPD_MAX 3000
// ==== 循迹（分模式） ====
#define M2_GAIN  35.0f
#define M2_DEAD  0.20f
#define M2_SPEED 280
// M4 A→B 过线不停
#define M4_GAIN  35.0f
#define M4_DEAD  0.20f
#define M4_SPEED 280
// M5/M6
#define M56_GAIN   35.0f
#define M56_DEAD   0.20f
#define M56_SPEED  280

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
	uint8_t uart_rx_buf[32];
	uint8_t uart_rx_idx = 0;
	// MaixCam
	float ball_pos_cm = 0.0f;
	float ball_target_cm = 0.0f;
	uint8_t ball_updated = 0;
	float ball_vel = 0.0f;           // ball velocity (cm/s)
	float ball_pos_prev = 0.0f;
	uint32_t ball_ts_prev = 0;
	int16_t left_target = 0, right_target = 0;
	//编码器
	uint16_t encL_last=0, encR_last=0;
	int32_t speedL=0, speedR=0;
	//速度环
	uint32_t last_pid_time=0;
	int32_t errorL=0,errorR=0, integralL=0,integralR=0;
	int32_t last_errorL=0,last_errorR=0;
	int32_t pid_outL=0,pid_outR=0;
	uint8_t first_sample=1;
	//OLED
	uint32_t last_volt_time=0;
	//状态机
	enum { M2_LAP=2, M3_BALL=3, M4_A2B=4, M5_FULL=5, M6_ANY=6 };
	uint8_t g_mode=M2_LAP, g_started=0, stopped=0;
	//计时
	volatile uint32_t g_seconds=0;
	uint32_t g_ab_time=0;
	volatile uint8_t g_timer_on=0;
		uint8_t g_pass_count=0;        // M4
	//步进
	volatile int32_t stepper_pos=0, stepper_target=0;
	uint8_t stepper_running=0;
	void Stepper_SetDir(uint8_t dir);
	void Stepper_SetSpeed(uint16_t pps);
	void Stepper_Move(int32_t steps);
	void Stepper_GoTo(int32_t pos);
	void Stepper_Stop(void);
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
	//函数声明
	void LeftSpeed_SET(int16_t speed);
	void RightSpeed_SET(int16_t speed);
	uint8_t Gray_Read(void);
	float Line_Error(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();
  MX_TIM4_Init();
  MX_ADC1_Init();
  MX_I2C2_Init();
  MX_USART2_UART_Init();
  MX_TIM6_Init();
  MX_TIM7_Init();
  /* USER CODE BEGIN 2 */
	HAL_UART_Receive_IT(&huart2, &uart_rx_buf[uart_rx_idx], 1);    
  OLED_Init();
  OLED_Clear();
//计时器
	HC595_Init();
	HC595_DisplayNum(0);
	HAL_TIM_Base_Start_IT(&htim6);
//步进
  Stepper_SetSpeed(500);     // init speed
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_RESET);
  


//  HAL_TIM_Base_Start_IT(&htim6);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // ====== 按键 ======
    if (HAL_GetTick() - last_pid_time >= 10)
    {
        static uint8_t btn_prev=1; static uint32_t btn_down=0;
        uint8_t btn = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_9);
        if(btn==0 && btn_prev==1) btn_down=HAL_GetTick();
        if(btn==1 && btn_prev==0){
            if(HAL_GetTick()-btn_down>1000){
                g_started=1; g_seconds=0; stopped=0; g_pass_count=0;
                g_timer_on=(g_mode!=M3_BALL); stepper_pos=0; stepper_target=0;
                first_sample=1;
            }else if(!g_started){
                g_mode=(g_mode==M6_ANY)?M2_LAP:g_mode+1;
            }
        }
        btn_prev=btn;

        // ====== 待命：停车 ======
        if(!g_started){
            left_target=0; right_target=0;
            last_pid_time=HAL_GetTick();
        }else{
        // ====== 运行 ======
        // -- 循迹参数选择 --
        float ln_gain, ln_dead; int16_t ln_speed;
        switch(g_mode){
        case M2_LAP: ln_gain=M2_GAIN; ln_dead=M2_DEAD; ln_speed=M2_SPEED; break;
        case M4_A2B: ln_gain=M4_GAIN; ln_dead=M4_DEAD; ln_speed=M4_SPEED; break;
        default:     ln_gain=M56_GAIN; ln_dead=M56_DEAD; ln_speed=M56_SPEED; break;
        }

        // -- 传感器 --
        uint8_t g = Gray_Read();
        float err = Line_Error();
        uint8_t cnt=0;
        for(int i=0;i<7;i++) if(g&(1<<i)) cnt++;

        // -- Ball PID --
        if(g_mode>=M3_BALL && ball_updated){
            ball_updated=0;
            float target=0.0f;
            if(g_mode==M6_ANY) target=ball_target_cm;
            float predicted = ball_pos_cm + ball_vel * BALL_PREDICT;
            float error = target - predicted;
            float abs_pos = (ball_pos_cm>0)?ball_pos_cm:(-ball_pos_cm);
            float kp, kv;
            if(abs_pos < BALL_DEAD){
                kp = BALL_KP0; kv = BALL_KV0;
            }else{
                float extra = abs_pos - BALL_DEAD;
                kp = BALL_KP0 + extra * BALL_KP_SLP;
                kv = BALL_KV0 + extra * BALL_KV_SLP;
                if(kp > BALL_KP_MAX) kp = BALL_KP_MAX;
                if(kv > BALL_KV_MAX) kv = BALL_KV_MAX;
            }
            int32_t steps=(int32_t)(error * kp - ball_vel * kv);
            if(steps>STEP_MAX)steps=STEP_MAX;
            if(steps<-STEP_MAX)steps=-STEP_MAX;
            float ea = (error>0)?error:(-error);
            float va = (ball_vel>0)?ball_vel:(-ball_vel);
            float spd = STEP_SPD_MIN + ea*50.0f + va*30.0f;
            if(spd>STEP_SPD_MAX)spd=STEP_SPD_MAX;
            Stepper_SetSpeed((uint16_t)spd);
            Stepper_GoTo(steps);
        }

        // -- M3 静止序列 --
        if(g_mode==M3_BALL){
            left_target=0; right_target=0;
            // M3 first move to verify stepper
            static uint8_t m3_first=1;
            if(m3_first){ m3_first=0; Stepper_Move(100); }
        }else{
        // -- 循迹 [M2/M4/M5/M6] --
        static int16_t last_dir=0;
        static uint8_t brake_cnt=0;

        if(stopped){
            if(brake_cnt<BRAKE_TICKS){
                left_target=-350; right_target=-350; brake_cnt++;
            }else{
                left_target=0; right_target=0;
            }
        }else if(cnt>=STOP_CNT && g_seconds>=3){
            if(g_mode==M4_A2B){
                g_pass_count++;
                if(g_pass_count==1){           // 第一次=B点
                    g_ab_time=g_seconds;
                }else{                         // 第二次=A点
                    stopped=1; brake_cnt=0; g_timer_on=0;
                }
            }else{
                stopped=1; brake_cnt=0; g_timer_on=0;
            }
        }else if(g!=0xFF && g!=0x00){
            if(!g_timer_on){g_timer_on=1; g_seconds=0;}
            if(err>-ln_dead && err<ln_dead) err=0.0f;
            int16_t corr=(int16_t)(err*ln_gain);
            if(corr>200)corr=200; if(corr<-200)corr=-200;
            left_target=ln_speed-corr; right_target=ln_speed+corr;
            if(err>0.3f)last_dir=1; else if(err<-0.3f)last_dir=-1;
        }else{
            left_target=-150*last_dir; right_target=150*last_dir;
        }
        }

        // ====== 速度PID ======
        uint16_t encL_now = (uint16_t)__HAL_TIM_GET_COUNTER(&htim4);
        uint16_t encR_now = (uint16_t)__HAL_TIM_GET_COUNTER(&htim2);
        if(first_sample){
            first_sample=0;
        }else{
            uint16_t diffL=(uint16_t)(encL_now-encL_last);
            uint16_t diffR=(uint16_t)(encR_now-encR_last);
            speedL=(int32_t)(int16_t)diffL;
            speedR=(int32_t)(int16_t)diffR;
            int32_t tL=(int32_t)(left_target*K_ENC_L);
            int32_t tR=(int32_t)(right_target*K_ENC_R);
            errorL=tL-speedL; errorR=tR+speedR;
            int32_t dL=errorL-last_errorL; int32_t dR=errorR-last_errorR;
            last_errorL=errorL; last_errorR=errorR;
            integralL+=errorL; integralR+=errorR;
            if(integralL>3000)integralL=3000; if(integralL<-3000)integralL=-3000;
            if(integralR>3000)integralR=3000; if(integralR<-3000)integralR=-3000;
            pid_outL=left_target+(int32_t)(errorL*KP_L)+(int32_t)(integralL*KI_L)+(int32_t)(dL*KD_L);
            pid_outR=right_target+(int32_t)(errorR*KP_R)+(int32_t)(integralR*KI_R)+(int32_t)(dR*KD_R);
            int32_t mxL=left_target+300; int32_t mxR=right_target+300;
            if(mxL>999)mxL=999; if(mxR>999)mxR=999;
            if(pid_outL<-999)pid_outL=-999; if(pid_outL>mxL)pid_outL=mxL;
            if(pid_outR<-999)pid_outR=-999; if(pid_outR>mxR)pid_outR=mxR;
        }
        encL_last=encL_now; encR_last=encR_now;
        last_pid_time=HAL_GetTick();
        } // end g_started

        // ====== 电机输出 ======
        LeftSpeed_SET(pid_outL); RightSpeed_SET(pid_outR);

        // ====== 数码管（4位全扫，不闪）======
        static uint32_t last_disp=0;
        if(HAL_GetTick()-last_disp>100){
            uint32_t show=(g_mode==M4_A2B&&g_ab_time)?g_ab_time:g_seconds;
            HC595_DisplayNum(show%10000); last_disp=HAL_GetTick();
        }
        HC595_DisplayDigit(0,g_disp_buf[0]);
        HC595_DisplayDigit(1,g_disp_buf[1]);
        HC595_DisplayDigit(2,g_disp_buf[2]);
        HC595_DisplayDigit(3,g_disp_buf[3]);

        // ====== OLED ======
        if(HAL_GetTick()-last_volt_time>=500){
            HAL_ADC_Start(&hadc1); HAL_ADC_PollForConversion(&hadc1,10);
            float vin=HAL_ADC_GetValue(&hadc1)*3.3f/4096.0f*11.03f;
            OLED_ShowString(0,0,(u8*)"V:"); OLED_ShowFloat(18,0,vin,2,2);

            if(g_mode==M3_BALL){
                OLED_ShowString(0,12,(u8*)"B:"); OLED_ShowFloat(18,12,ball_pos_cm,3,1);
            }else{
                uint8_t gg=Gray_Read(); char b[8];
                for(int i=0;i<7;i++)b[6-i]=(gg&(1<<i))?'1':'0'; b[7]=0;
                OLED_ShowString(0,12,(u8*)"G:"); OLED_ShowString(18,12,(u8*)b);
                if(g_mode>=M4_A2B){
                    OLED_ShowString(0,24,(u8*)"B:"); OLED_ShowFloat(18,24,ball_pos_cm,3,1);
                }
            }
            char mbuf[12];
            uint32_t ts=(g_mode==M4_A2B&&g_ab_time)?g_ab_time:g_seconds;
            sprintf(mbuf, "M%d%c T:%3lu", g_mode, g_started ? '*' : '-', (unsigned long)(ts % 1000));
            OLED_ShowString(0,48,(u8*)mbuf);
            OLED_Refresh_Gram(); last_volt_time=HAL_GetTick();
        }
    } // end if(10ms)
  /* USER CODE END 3 */
}
}
	

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

// 返回值: 1=检测到停车线, 0=没有
uint8_t StopLine_Detected(void)
{
    uint8_t g = Gray_Read();
    uint8_t count = 0;
    for (int i = 0; i < 8; i++)
    {
        if (g & (1 << i)) count++;
    }
    return (count >= 5);  // ≥5路看到黑色，判定为停车线
}
//灰度模块
		uint8_t Gray_Read(void)
	{
    uint8_t val = 0;
    val |= (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_0)) ? 0x01 : 0x00;
    val |= (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_1)) ? 0x02 : 0x00;
    val |= (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_2)) ? 0x04 : 0x00;
    val |= (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_3)) ? 0x08 : 0x00;
    val |= (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_5))  ? 0x10 : 0x00;
    val |= (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_7))  ? 0x20 : 0x00;
    val |= (HAL_GPIO_ReadPin(GPIOD, GPIO_PIN_2))  ? 0x40 : 0x00;
    return val;
	}

		float Line_Error(void)
		{
		    uint8_t g = Gray_Read();
		    int32_t sum = 0, count = 0;
		    for (int i = 0; i < 8; i++)
		    {
		        if (g & (1 << i))
		        {
		            sum   += i * 100;
		            count += 100;
		        }
		    }
		    if (count == 0) return 0.0f;
		    return (float)sum / count - 3.0f;
		}
		
		
		
	//左右轮转速函数
		
		
		
	void LeftSpeed_SET(int16_t speed)
	{
		if (speed > 999) speed = 999;
		if (speed < -999) speed = -999;
		if (speed >= 0)
		{
			__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, speed);
			__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 0);  
		}
		if (speed < 0)
		{
			__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);   
			__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, -speed);  
		}
	}
		void RightSpeed_SET(int16_t speed)
	{
		if (speed > 999) speed = 999;
		if (speed < -999) speed = -999;
		if (speed >= 0)
		{
			__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, speed);
			__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, 0);  
		}
		if (speed < 0)
		{
			__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, 0);   
			__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, -speed);  
		}
	}

	void Stepper_SetDir(uint8_t dir)
	{
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, dir ? GPIO_PIN_SET : GPIO_PIN_RESET);
	}

	void Stepper_SetSpeed(uint16_t pps)
	{
    if (pps == 0) pps = 1;
    uint32_t period = 1000000 / (pps * 2) - 1;  // ×2因为翻转一次=半个脉冲
    __HAL_TIM_SET_AUTORELOAD(&htim7, period);
    __HAL_TIM_SET_COUNTER(&htim7, 0);
	}

	void Stepper_Move(int32_t steps) 
	{
    Stepper_SetDir(steps >= 0);
		stepper_target = stepper_pos + steps;
    stepper_running = 1;
    HAL_TIM_Base_Start_IT(&htim7);
	}

	void Stepper_GoTo(int32_t pos)
	{
    Stepper_Move(pos - stepper_pos);
	}

	void Stepper_Stop(void) 
	{
    HAL_TIM_Base_Stop_IT(&htim7);
	}

	//串口
	void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
	
	//串口传入控制信号
	// MaixCam 文本协议: X:12.5\n (mm)
	if (huart->Instance == USART2)
{
    if (uart_rx_buf[uart_rx_idx] == '\n')
    {
        uart_rx_buf[uart_rx_idx] = '\0';
        float mm;
        if (sscanf((char*)uart_rx_buf, "X:%f", &mm) == 1)
        {
            ball_pos_cm = -mm;  // mm
            // velocity
            uint32_t now = HAL_GetTick();
            if (ball_ts_prev != 0) {
                float dt = (now - ball_ts_prev) / 1000.0f;
                if (dt > 0.001f) ball_vel = (ball_pos_cm - ball_pos_prev) / dt;
            }
            ball_pos_prev = ball_pos_cm;
            ball_ts_prev = now;
            ball_updated = 1;
        }
        uart_rx_idx = 0;
    }
    else
    {
        uart_rx_idx++;
        if (uart_rx_idx >= 31) uart_rx_idx = 0;
    }
    HAL_UART_Receive_IT(&huart2, &uart_rx_buf[uart_rx_idx], 1);
}
	

} 



// TIM6(1Hz) + TIM7(步进) 共用回调
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6) {
        if (g_timer_on) g_seconds++;
        return;
    }
    if (htim->Instance == TIM7) {
        // 翻转STEP = 半个脉冲
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_15);

        // 每次上升沿走一步，所以每进两次中断计一步
        static uint8_t toggle = 0;
        toggle = !toggle;
        if (toggle) {
            if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_14) == GPIO_PIN_SET)
                stepper_pos++;
            else
                stepper_pos--;

            // 走到目标就停
            if (stepper_pos == stepper_target)
                HAL_TIM_Base_Stop_IT(&htim7);
        }
        return;
    }  
}




/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */

