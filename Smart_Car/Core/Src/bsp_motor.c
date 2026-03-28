#include "bsp_motor.h"

// 外部引用 CubeMX 生成的 TIM1 句柄
extern TIM_HandleTypeDef htim1;

// 内部静态函数：底层电机极性封装
static void Motor_SetDir(GPIO_TypeDef* port1, uint16_t pin1, GPIO_TypeDef* port2, uint16_t pin2, int state) {
    if (state == 1) {        // 正转
        HAL_GPIO_WritePin(port1, pin1, GPIO_PIN_SET);
        HAL_GPIO_WritePin(port2, pin2, GPIO_PIN_RESET);
    } else if (state == -1) {// 反转
        HAL_GPIO_WritePin(port1, pin1, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(port2, pin2, GPIO_PIN_SET);
    } else {                 // 刹车
        HAL_GPIO_WritePin(port1, pin1, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(port2, pin2, GPIO_PIN_RESET);
    }
}

void BSP_Motor_Init(void) {
    // 启动四路 PWM 输出
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_4);
    
    // 默认锁死底盘，防止上电乱窜
    BSP_Car_Action('S');
}

void BSP_Car_Action(char action) {
    switch(action) {
        case 'F': // 前进
            Motor_SetDir(LF_IN1_GPIO_Port, LF_IN1_Pin, LF_IN2_GPIO_Port, LF_IN2_Pin, 1);
            Motor_SetDir(LR_IN1_GPIO_Port, LR_IN1_Pin, LR_IN2_GPIO_Port, LR_IN2_Pin, 1);
            Motor_SetDir(RF_IN1_GPIO_Port, RF_IN1_Pin, RF_IN2_GPIO_Port, RF_IN2_Pin, 1);
            Motor_SetDir(RR_IN1_GPIO_Port, RR_IN1_Pin, RR_IN2_GPIO_Port, RR_IN2_Pin, 1);
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, MAX_SPEED); // LF
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, MAX_SPEED); // LR
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, MAX_SPEED); // RF
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, MAX_SPEED); // RR
            break;
            
        case 'S': // 停止
            Motor_SetDir(LF_IN1_GPIO_Port, LF_IN1_Pin, LF_IN2_GPIO_Port, LF_IN2_Pin, 0);
            Motor_SetDir(LR_IN1_GPIO_Port, LR_IN1_Pin, LR_IN2_GPIO_Port, LR_IN2_Pin, 0);
            Motor_SetDir(RF_IN1_GPIO_Port, RF_IN1_Pin, RF_IN2_GPIO_Port, RF_IN2_Pin, 0);
            Motor_SetDir(RR_IN1_GPIO_Port, RR_IN1_Pin, RR_IN2_GPIO_Port, RR_IN2_Pin, 0);
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, 0);
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 0);
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, 0);
            break;
            
        case 'L': // 原地左转 (左侧反转，右侧正转)
            Motor_SetDir(LF_IN1_GPIO_Port, LF_IN1_Pin, LF_IN2_GPIO_Port, LF_IN2_Pin, -1);
            Motor_SetDir(LR_IN1_GPIO_Port, LR_IN1_Pin, LR_IN2_GPIO_Port, LR_IN2_Pin, -1);
            Motor_SetDir(RF_IN1_GPIO_Port, RF_IN1_Pin, RF_IN2_GPIO_Port, RF_IN2_Pin, 1);
            Motor_SetDir(RR_IN1_GPIO_Port, RR_IN1_Pin, RR_IN2_GPIO_Port, RR_IN2_Pin, 1);
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, TURN_SPEED); 
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, TURN_SPEED); 
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, TURN_SPEED); 
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, TURN_SPEED); 
            break;
            
        case 'R': // 原地右转 (左侧正转，右侧反转)
            Motor_SetDir(LF_IN1_GPIO_Port, LF_IN1_Pin, LF_IN2_GPIO_Port, LF_IN2_Pin, 1);
            Motor_SetDir(LR_IN1_GPIO_Port, LR_IN1_Pin, LR_IN2_GPIO_Port, LR_IN2_Pin, 1);
            Motor_SetDir(RF_IN1_GPIO_Port, RF_IN1_Pin, RF_IN2_GPIO_Port, RF_IN2_Pin, -1);
            Motor_SetDir(RR_IN1_GPIO_Port, RR_IN1_Pin, RR_IN2_GPIO_Port, RR_IN2_Pin, -1);
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, TURN_SPEED); 
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, TURN_SPEED); 
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, TURN_SPEED); 
            __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, TURN_SPEED); 
            break;
    }
}