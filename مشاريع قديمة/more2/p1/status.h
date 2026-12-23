/*
 * status.h - رموز الحالة (أعداد صحيحة فقط)
 *
 * رموز ثابتة ولها أسماء نصية (cd_status_name) لتكون مفتاح ترجمة في نظام
 * السجلات لاحقاً. مفصولة عن policy.h ليستعملها حساب ثابت الفاصلة دون math.h.
 */
#ifndef CD_STATUS_H
#define CD_STATUS_H

#include "cdtab.h"

typedef enum {
    CD_OK = 0,
    CD_ERR_DIV_ZERO = 1,        /* قسمة على صفر في وضع ERROR       */
    CD_ERR_INDETERMINATE = 2,   /* صيغة غير معرّفة (0/0 إسقاطياً)   */
    CD_ERR_NOT_ORTHONORMAL = 3, /* متجهان ليسا متعامدين طبيعيين     */
    CD_ERR_DEGENERATE = 4,      /* متجهان معدومان أو متوازيان       */
    CD_ERR_DIM = 5,             /* بُعد غير صالح (ليس قوة للعدد 2 أو أكبر من CD_MAX_DIM) */
    CD_ERR_INDEX = 6,           /* رقم خارج النطاق                  */
    CD_ERR_BAD_TREE = 7,        /* شجرة قانون غير صالحة             */
    CD_ERR_UNSET_PARAM = 8,     /* القانون يستعمل معاملاً لم يُضبط   */
    CD_ERR_NON_FINITE = 9,      /* ظهرت قيمة NaN أو inf في الحالة    */
    CD_ERR_UNSTABLE = 10        /* المحاكاة لا تستقر ضمن التسامح     */
} cd_status;

CD_INLINE const char *cd_status_name(cd_status s)
{
    switch (s) {
    case CD_OK:                  return "CD_OK";
    case CD_ERR_DIV_ZERO:        return "CD_ERR_DIV_ZERO";
    case CD_ERR_INDETERMINATE:   return "CD_ERR_INDETERMINATE";
    case CD_ERR_NOT_ORTHONORMAL: return "CD_ERR_NOT_ORTHONORMAL";
    case CD_ERR_DEGENERATE:      return "CD_ERR_DEGENERATE";
    case CD_ERR_DIM:             return "CD_ERR_DIM";
    case CD_ERR_INDEX:           return "CD_ERR_INDEX";
    case CD_ERR_BAD_TREE:        return "CD_ERR_BAD_TREE";
    case CD_ERR_UNSET_PARAM:     return "CD_ERR_UNSET_PARAM";
    case CD_ERR_NON_FINITE:      return "CD_ERR_NON_FINITE";
    case CD_ERR_UNSTABLE:        return "CD_ERR_UNSTABLE";
    }
    return "CD_ERR_UNKNOWN";
}

#endif /* CD_STATUS_H */
