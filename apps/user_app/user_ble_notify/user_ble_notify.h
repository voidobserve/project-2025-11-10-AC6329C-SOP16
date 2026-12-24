#ifndef __USER_BLE_NOTIFY_H__
#define __USER_BLE_NOTIFY_H__

#include "typedef.h"

/*
 * BLE notify 发送队列（设备 -> APP 的状态回报/指令回包）
 *
 * 生产者（任意线程、中断）：user_ble_notify_obj.param_put(buff, len)
 *   - 只做短临界区内的 memcpy + 入队，然后 os_sem_post，不等待协议栈；
 *   - 入参 len 必须在 1 ~ USER_BLE_NOTIFY_SEND_BUFF_MAX_LEN。
 * 消费者（仅 usr_ble_task 线程）：user_ble_notify_obj.param_handle()
 *   - 无数据时阻塞在信号量上；醒来后逐帧探测协议栈缓存并发送。
 *
 * 丢帧策略：队满覆盖最旧帧；发送长期失败重试 50 次后丢最旧帧；
 * 蓝牙未连接（ZD_HCI_handle == 0）时一次性清空陈旧帧。
 */
#define USER_BLE_NOTIFY_SEND_BUFF_MAX_LEN 30
#define USER_BLE_NOTIFY_SEND_BUFF_MAX_NUM 40

typedef struct
{
    u8 send_buff[USER_BLE_NOTIFY_SEND_BUFF_MAX_NUM]
                [USER_BLE_NOTIFY_SEND_BUFF_MAX_LEN];
    u16 send_buff_len[USER_BLE_NOTIFY_SEND_BUFF_MAX_NUM];
    u8 send_buff_head; // 写索引（先自增再写入）
    u8 send_buff_tail; // 最近一次已发出的槽位，下一帧取 tail + 1
    u8 send_buff_num;  // 当前积压帧数，0 空 / 最大值 40

    void (*param_put)(u8 *buff, u16 len);
    void (*param_handle)(void);
} user_ble_notify_t;

extern volatile user_ble_notify_t user_ble_notify_obj;

/* 初始化信号量，必须在任何 param_put()/创建 usr_ble_task 之前调用一次 */
void user_ble_notify_init(void);

#endif
