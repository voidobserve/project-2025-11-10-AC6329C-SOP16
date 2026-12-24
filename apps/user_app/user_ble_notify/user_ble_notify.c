#include "user_ble_notify.h"
#include "system/includes.h"
#include "cpu.h"
#include "btstack_typedef.h"
#include "ble_user.h"
#include "btstack/le/att.h"
#include "ble_multi_profile.h"
#include "le_gatt_common.h"

#define BLE_NOTIFY_RETRY_MAX 50

extern volatile hci_con_handle_t ZD_HCI_handle;

static OS_SEM ble_notify_sem;

static void ble_notify_lock(void)
{
    local_irq_disable();
}

static void ble_notify_unlock(void)
{
    local_irq_enable();
}

static void ble_notify_param_put(u8 *buff, u16 len);
static void ble_notify_param_handle(void);

volatile user_ble_notify_t user_ble_notify_obj = {
    .send_buff_head = 0,
    .send_buff_tail = 0,
    .send_buff_num = 0,
    .param_put = ble_notify_param_put,
    .param_handle = ble_notify_param_handle,
};

void user_ble_notify_init(void)
{
    os_sem_create(&ble_notify_sem, 0);
}

static void ble_notify_param_put(u8 *buff, u16 len)
{
    u8 was_full;

    if (!buff || len == 0 || len > USER_BLE_NOTIFY_SEND_BUFF_MAX_LEN) {
        return;
    }

    ble_notify_lock();
    was_full = (user_ble_notify_obj.send_buff_num >=
                USER_BLE_NOTIFY_SEND_BUFF_MAX_NUM);
    user_ble_notify_obj.send_buff_head++;
    if (user_ble_notify_obj.send_buff_head >=
        USER_BLE_NOTIFY_SEND_BUFF_MAX_NUM) {
        user_ble_notify_obj.send_buff_head = 0;
    }
    memcpy(user_ble_notify_obj.send_buff[user_ble_notify_obj.send_buff_head],
           buff, len);
    user_ble_notify_obj.send_buff_len[user_ble_notify_obj.send_buff_head] = len;
    if (was_full) {
        // 覆盖最旧槽后 tail 同步前移，保持 tail+1 为最旧帧（FIFO 顺序不被打乱）
        user_ble_notify_obj.send_buff_tail = user_ble_notify_obj.send_buff_head;
    } else {
        user_ble_notify_obj.send_buff_num++;
    }
    ble_notify_unlock();

    os_sem_post(&ble_notify_sem);
}

/* 消费者本地待发帧：先拷贝再释放槽位，避免发送探测期间被生产者覆盖 */
static u8 ble_notify_pending_buf[USER_BLE_NOTIFY_SEND_BUFF_MAX_LEN];
static u16 ble_notify_pending_len;
static u8 ble_notify_has_pending;

static int ble_notify_fetch_one(void)
{
    u8 tail;

    ble_notify_lock();
    if (user_ble_notify_obj.send_buff_num == 0) {
        ble_notify_unlock();
        return 0;
    }
    tail = user_ble_notify_obj.send_buff_tail + 1;
    if (tail >= USER_BLE_NOTIFY_SEND_BUFF_MAX_NUM) {
        tail = 0;
    }
    ble_notify_pending_len = user_ble_notify_obj.send_buff_len[tail];
    memcpy(ble_notify_pending_buf, user_ble_notify_obj.send_buff[tail],
           ble_notify_pending_len);
    user_ble_notify_obj.send_buff_tail = tail;
    user_ble_notify_obj.send_buff_num--;
    ble_notify_unlock();

    ble_notify_has_pending = 1;
    return 1;
}

static void ble_notify_drop_all(void)
{
    ble_notify_lock();
    user_ble_notify_obj.send_buff_num = 0;
    user_ble_notify_obj.send_buff_tail = user_ble_notify_obj.send_buff_head;
    ble_notify_unlock();
}

static void ble_notify_param_handle(void)
{
    u8 retry = 0;

    while (1) {
        os_sem_pend(&ble_notify_sem, 0);

        while (ble_notify_has_pending ||
               user_ble_notify_obj.send_buff_num > 0) {
            if (ZD_HCI_handle == 0) {
                ble_notify_has_pending = 0;
                ble_notify_drop_all();
                break;
            }

            if (!ble_notify_has_pending && !ble_notify_fetch_one()) {
                break;
            }

            int ret = GATT_CMD_RET_BUSY;
            if (ble_comm_att_check_send(ZD_HCI_handle,
                                        ble_notify_pending_len)) {
                ret = ble_comm_att_send_data(
                    ZD_HCI_handle, ATT_CHARACTERISTIC_fff1_01_VALUE_HANDLE,
                    ble_notify_pending_buf, ble_notify_pending_len,
                    ATT_OP_AUTO_READ_CCC);
            }

            if (ret != GATT_OP_RET_SUCESS) {
                if (ret == GATT_CMD_USE_CCC_FAIL ||
                    ret == GATT_CMD_STACK_NOT_RUN ||
                    ret == GATT_CMD_PARAM_ERROR) {
                    // 通知未使能/协议栈未运行等不可重试错误：直接丢本帧
                    ble_notify_has_pending = 0;
                    retry = 0;
                    continue;
                }
                if (++retry >= BLE_NOTIFY_RETRY_MAX) {
                    retry = 0;
                    ble_notify_has_pending = 0; // 放弃超时的最旧帧
                }
                os_time_dly(1);
                continue;
            }

            ble_notify_has_pending = 0;
            retry = 0;
        }
    }
}
