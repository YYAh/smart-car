#ifndef __BSP_MOTOR_H
#define __BSP_MOTOR_H

#include "main.h"

// 满速限幅 (最大1000)
#define MAX_SPEED 600   
// 转向限幅
#define TURN_SPEED 400  

// 底盘硬件初始化
void BSP_Motor_Init(void);
// 运动学动作分发接口
void BSP_Car_Action(char action);

#endif /* __BSP_MOTOR_H */