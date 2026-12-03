#include "eke_example.h"
#include "EasyElliptic.h"
#include "EasyArithm.h"
#if defined USE_EXE
#   include "CleanKey.h"
#endif	/* USE_EXE */


/*! \defgroup grpECCArithm Арифметические функции, использующиеся при реализации эллиптической подписи.
*
*/
/*! \defgroup grpEllipticCurve Функции работы с объектами эллиптической кривой.
*
*/
/*! \defgroup grpECCAdd Функции сложения точек эллиптической кривой.
*
*/
/*! \defgroup grpECCMultiple Функции вычисления кратной эллиптической точки.
*
*/


/*-------------------------------------------------------------------
Функции работы с объектом "эллиптическая кривая"
---------------------------------------------------------------------*/
/*! \internal
* \ingroup grpEllipticCurve
* \brief Создание структуры точки эллиптической кривой.
* Координаты задаются в виде 64-битных векторов.
*
* \param X [in]  Координата x.
* \param Y [in]  Координата y.
* \param Z [in]  Координата z.
* \param SizeP [in] Длина модуля в байтах
* \return Указатель на структуру ELLIPTIC_POINT либо NULL в
*  случае неуспеха.
*/
LPELLIPTIC_POINT CreateEllipticPoint(
    pCP_CALL_CTX pCallCtx,
    const uint64_t *X,
    const uint64_t *Y,
    const uint64_t *Z,
    uint32_t SizeP)
{
    LPELLIPTIC_POINT ElPoint = NULL;
    uint32_t QW_modlen = SizeP / sizeof(uint64_t);
    UNUSED(pCallCtx);

    ElPoint = (LPELLIPTIC_POINT)malloc(sizeof(ELLIPTIC_POINT));
    if (!ElPoint)
	return NULL;

    ElPoint->x = (uint64_t*)malloc(3 * SizeP);
    if (!ElPoint->x) {
	free(ElPoint);
	return NULL;
    }
    memset(ElPoint->x, 0, 3 * SizeP);

    ElPoint->y = ElPoint->x + QW_modlen;
    ElPoint->z = ElPoint->y + QW_modlen;

    if (X) memcpy(ElPoint->x, X, SizeP);
    if (Y) memcpy(ElPoint->y, Y, SizeP);
    if (Z) memcpy(ElPoint->z, Z, SizeP);

    ElPoint->NullPoint = 0;
    ElPoint->PointType = 0;

    return ElPoint;
}


/*! \internal
* \ingroup grpEllipticCurve
* \brief Копирование структуры точки эллиптической кривой.
*
* \param TagElPoint [in/out]  Указатель на структуру копируемой точки.
* \param SrcElPoint [in]  Указатель на структуру копии точки.
* \param pEllipticCv [in]  Указатель на структуру эллиптической кривой.
* \return TRUE в случае успеха, FALSE в случае ошибки.
*/
void CopyEllipticPoint(LPELLIPTIC_POINT TagElPoint,
    const LPELLIPTIC_POINT SrcElPoint,
    const LPELLIPTIC_CURVE pEllipticCv)
{
    if (!TagElPoint || !SrcElPoint || !pEllipticCv)
	return;

    memcpy(TagElPoint->x, SrcElPoint->x, pEllipticCv->dwModLen);
    memcpy(TagElPoint->y, SrcElPoint->y, pEllipticCv->dwModLen);
    memcpy(TagElPoint->z, SrcElPoint->z, pEllipticCv->dwModLen);

    TagElPoint->NullPoint = SrcElPoint->NullPoint;
    TagElPoint->PointType = SrcElPoint->PointType;
}

/*! \internal
* \ingroup grpEllipticCurve
* \brief Уничтожение структуры точки эллиптической кривой.
*
* \param ElPoint [in]  Указатель на структуру уничтожаемой точки.
* \return TRUE в случае успеха, FALSE в противном случае.
*/
void DestroyEllipticPoint(pCP_CALL_CTX pCallCtx, LPELLIPTIC_POINT ElPoint)
{
    UNUSED(pCallCtx);

    if (ElPoint) {
	free(ElPoint->x);
	free(ElPoint);
    }
}

/*! \internal
* \ingroup grpEllipticCurve
* \brief Создание структуры эллиптической кривой ELLIPTIC_CURVE.
*
* \param ELParams [in]  Идентификатор параметров эллиптической кривой.
* \return Указатель на структуру ELLIPTIC_CURVE либо NULL в
*  случае неуспеха.
*/
LPELLIPTIC_CURVE CreateEllipticCurve(pCP_CALL_CTX pCallCtx, const PCERT_GR3410_PARAMETERS ELParams)
{
    LPELLIPTIC_POINT StartElPoint = NULL;
    uint64_t  *X = NULL, *Z = NULL;
    DWORD SizeP;
    LPELLIPTIC_CURVE pEllipticCv = NULL;

    if (!ELParams)
	return NULL;

    SizeP = ELParams->P->dwDataLen;

    X = (puint64_t)malloc(2 * SizeP);
    if (!X)
	return NULL;

    memset(X, 0, 2 * SizeP);

    if (ELParams->X->dwDataLen == sizeof(DWORD))
    {
	X[0] = (uint64_t)*((DWORD*)ELParams->X->pbData);
    }
    else
    {
	if (ELParams->X->dwDataLen == SizeP)
	{
	    memcpy(X, ELParams->X->pbData, SizeP);
	}
	else
	{
	    free(X);
	    return FALSE;
	}
    }

    Z = X + (SizeP / sizeof(uint64_t));
    Z[0] = 1;

    pEllipticCv = (LPELLIPTIC_CURVE)malloc(sizeof(ELLIPTIC_CURVE));

    if (!pEllipticCv)
	goto DONE;

    if (ELParams->A->dwDataLen > sizeof(DWORD))
	pEllipticCv->dwIsNotDwA = 1;
    pEllipticCv->pa = ELParams->A->pbData;
    pEllipticCv->a = *pEllipticCv->pa;
    pEllipticCv->b = (puint64_t)ELParams->B->pbData;
    pEllipticCv->p = (puint64_t)ELParams->P->pbData;
    pEllipticCv->q = (puint64_t)ELParams->Q->pbData;
    pEllipticCv->p_32 = (uint32_t*)ELParams->P32->pbData;
    pEllipticCv->q_32 = (uint32_t*)ELParams->Q32->pbData;
    pEllipticCv->dwModLen = SizeP;
    pEllipticCv->sign_a = (ELParams->dwPointType == 0)? ELParams->Sign : 0;
    pEllipticCv->dwPointType = ELParams->dwPointType;

    StartElPoint = CreateEllipticPoint(pCallCtx, X, (puint64_t)((PCERT_GR3410_PARAMETERS)ELParams)->Y->pbData, Z, SizeP);

    if (!StartElPoint)
	goto DONE;

    StartElPoint->PointType = 0;
    pEllipticCv->pPoint = StartElPoint;

    free(X);
    return pEllipticCv;
DONE:
    free(X);
    DestroyEllipticPoint(pCallCtx, StartElPoint);
    free(pEllipticCv);
    return NULL;
}



/*! \internal
* \ingroup grpEllipticCurve
* \brief Уничтожение структуры эллиптической кривой.
*
* \param pEllipticCv [in]  Указатель на структуру уничтожаемой кривой.
*/
void DestroyEllipticCurve(pCP_CALL_CTX pCallCtx, LPELLIPTIC_CURVE pEllipticCv)
{
    if (pEllipticCv) {
        DestroyEllipticPoint(pCallCtx, pEllipticCv->pPoint);
	free(pEllipticCv);
    }
}



/*! \internal
* \ingroup grpEllipticCurve
* \brief Приведение эллиптических точек к общему знаменателю.
*
* \param ElP_1 [in/out]  Указатель на первую эллиптическую точку, приводимую
*  к общему знаменателю Z.
* \param ElP_2 [in/out] Указатель на вторую эллиптическую точку, приводимую
*  к общему знаменателю Z.
* \param pEllipticCv [in] Указатель на структуру ELLIPTIC_CURVE.
* \return TRUE в случае успеха, FALSE в случае ошибки.
*/
BOOL ReduceElPointsToCommonZ(pCP_CALL_CTX pCallCtx,
    LPELLIPTIC_POINT ElP_1, LPELLIPTIC_POINT ElP_2,
    const LPELLIPTIC_CURVE pEllipticCv)
{
    BOOL Rez = TRUE;

    if (!ElP_1 || !ElP_2 || !pEllipticCv)
	return FALSE;

    if (ElP_1->NullPoint || ElP_2->NullPoint)
	return TRUE;

    Rez &= MultModP_Common(pCallCtx, ElP_1->x, ElP_1->x, ElP_2->z, pEllipticCv->p, pEllipticCv->dwModLen);
    Rez &= MultModP_Common(pCallCtx, ElP_1->y, ElP_1->y, ElP_2->z, pEllipticCv->p, pEllipticCv->dwModLen);
    Rez &= MultModP_Common(pCallCtx, ElP_2->x, ElP_2->x, ElP_1->z, pEllipticCv->p, pEllipticCv->dwModLen);
    Rez &= MultModP_Common(pCallCtx, ElP_2->y, ElP_2->y, ElP_1->z, pEllipticCv->p, pEllipticCv->dwModLen);
    Rez &= MultModP_Common(pCallCtx, ElP_1->z, ElP_1->z, ElP_2->z, pEllipticCv->p, pEllipticCv->dwModLen);

    memcpy(ElP_2->z, ElP_1->z, pEllipticCv->dwModLen);

    return Rez;
}

/*! \internal
* \ingroup grpEllipticCurve
* \brief Нормализация  точки эллиптической кривой
*  ( приведение к знаменателю Z=1).
*
* \param pEllipticCv [in] Указатель на структуру ELLIPTIC_CURVE.
* \param CurrentElPoint [in/out]  Указатель на эллиптическую точку, приводимую
*  к  знаменателю Z=1.
* \return TRUE в случае успеха, FALSE в случае ошибки.
*/
BOOL NormalizeElPoint(pCP_CALL_CTX pCallCtx,
    const LPELLIPTIC_CURVE pEllipticCv,
    const LPELLIPTIC_POINT CurrentElPoint)
{
    uint32_t SizeP, QW_modlen;
    BOOL Rez = TRUE;
    uint64_t *b64 = NULL;

    if (!pEllipticCv || !CurrentElPoint)
	return FALSE;

    SizeP = pEllipticCv->dwModLen;
    QW_modlen = SizeP / sizeof(uint64_t);

    if (CurrentElPoint->NullPoint)
	return TRUE;

    if (n_is_zero64(CurrentElPoint->z, SizeP / sizeof(uint64_t)))
	return FALSE;

    b64 = (uint64_t*)malloc(BYTE_MODLEN_512);
    if (!b64)
	return FALSE;

    Rez &= IsEllipticPoint_Common(pCallCtx, CurrentElPoint, pEllipticCv);
    Rez &= EuclidInversModP_64(pCallCtx, b64, CurrentElPoint->z, pEllipticCv->p, QW_modlen);
    Rez &= MultModP_Common(pCallCtx, CurrentElPoint->x, CurrentElPoint->x, b64, pEllipticCv->p, pEllipticCv->dwModLen);
    Rez &= MultModP_Common(pCallCtx, CurrentElPoint->y, CurrentElPoint->y, b64, pEllipticCv->p, pEllipticCv->dwModLen);

    memset(&CurrentElPoint->z[1], 0, (QW_modlen - 1) * sizeof(uint64_t));
    CurrentElPoint->z[0] = 1;

    Rez &= IsEllipticPoint_Common(pCallCtx, CurrentElPoint, pEllipticCv);

    free(b64);

    return Rez;
}

/*! \internal
* \ingroup grpEllipticCurve
* \brief Рандомизация  точки эллиптической кривой
*  ( приведение к случайному знаменателю ).
*
* \param pEllipticCv [in] Указатель на структуру ELLIPTIC_CURVE.
* \param ElPoint [in/out]  Указатель на эллиптическую точку, приводимую
*  к случайному знаменателю.
* \param pMask [in]  Указатель на случайную величину, модифицирующую точку.
* \return TRUE в случае успеха, FALSE в случае ошибки.
*/
BOOL RandomizeZ(pCP_CALL_CTX pCallCtx,
    const LPELLIPTIC_CURVE pEllipticCv,
    LPELLIPTIC_POINT ElPoint,
    LPBYTE pMask)
{
    BOOL Rez = TRUE;

    if (!pMask || !pEllipticCv || !ElPoint)
	return FALSE;

    Rez &= MultModP_Common(pCallCtx, ElPoint->x, ElPoint->x, (puint64_t)pMask, pEllipticCv->p, pEllipticCv->dwModLen);
    Rez &= MultModP_Common(pCallCtx, ElPoint->y, ElPoint->y, (puint64_t)pMask, pEllipticCv->p, pEllipticCv->dwModLen);
    Rez &= MultModP_Common(pCallCtx, ElPoint->z, ElPoint->z, (puint64_t)pMask, pEllipticCv->p, pEllipticCv->dwModLen);

    return Rez;
}

/*-------------------------------------------------------------------
Функции вычисления кратной точки
---------------------------------------------------------------------*/
static BOOL GornerMult(pCP_CALL_CTX pCallCtx, const LPELLIPTIC_CURVE pEllipticCv,
    uint32_t *Multiplier, LPELLIPTIC_POINT A, LPELLIPTIC_POINT B,
    pD_PARMS pd_prms)
{
    int i, j;
    DWORD start = 1;
    BOOL dRes = TRUE;
    uint32_t SizeP;

    if (!pEllipticCv || !Multiplier || !A || !B || !pd_prms)
	return FALSE;

    SizeP = pEllipticCv->dwModLen;

    for (i = SizeP / sizeof(uint32_t) - 1; i >= 0; i--)
    {
	for (j = 8 * sizeof(uint32_t) - 1; j >= 0; j--)
	{
	    if (((Multiplier[i]) >> j) & 1)
	    {
		if (start)
		    start = 0;
		else
		   dRes &= AddElPoints_Common(pCallCtx, A, A, B, pEllipticCv, pd_prms);
	    }
	    if (!start && (i > 0 || j > 0))
		dRes &= DoubleElPoint_Common(pCallCtx, A, A, pEllipticCv, pd_prms);
	}
    }
    return dRes;
}


/*! \internal
* \ingroup grpECCMultiple
* \brief Вычисление кратной точки для порождающей точки A эллиптической кривой:
* Res = M_Multiplier * A (над ECC pEllipticCv)
* Аргументы функции:
* pEllipticCv	  - Указатель на структуру ELLIPTIC_CURVE
* A	  - точка - основание
* M_Multiplier  - кратность.
*
* \param pEllipticCv [in]  Указатель на структуру ELLIPTIC_CURVE.
* \param ResElPoint [out]  Результат - кратная точка.
* \param Tab [in]  Таблица кратных точек (для будущего развития кода).
* \param Multiplier [in]  Кратность в формате последовательности DWORD.
* \param dwTabType [in] Тип таблицы (для будущего развития кода).
* \return TRUE в случае успеха, FALSE при ошибке.
*/
BOOL
EllipticTabMultiple(pCP_CALL_CTX pCallCtx,
    const LPELLIPTIC_CURVE pEllipticCv,
    LPELLIPTIC_POINT ResElPoint,
    uint64_t *Tab,
    uint32_t *Multiplier,
    DWORD dwTabType)
{
    LPELLIPTIC_POINT Bpoint = NULL;
    pD_PARMS pd_prms = NULL;
    BOOL dRes = TRUE;
    uint32_t SizeP;

    /*для будущего развития кода*/
    UNUSED(dwTabType);
    UNUSED(Tab);

    if (!Multiplier || !ResElPoint || !pEllipticCv)
	return FALSE;

    SizeP = pEllipticCv->dwModLen;

    pd_prms = (pD_PARMS)malloc(sizeof(D_PARMS));
    if (!pd_prms)
	return FALSE;

    memset(pd_prms, 0, sizeof(D_PARMS));

    Bpoint = CreateEllipticPoint(pCallCtx, NULL, NULL, NULL, SizeP);

    if (!Bpoint)
    {
	free(pd_prms);
	return FALSE;
    }

    ResElPoint->PointType = Bpoint->PointType = pEllipticCv->pPoint->PointType;

    if (n_is_zero64(ResElPoint->z, SizeP / sizeof(uint64_t)))
    {
	CopyEllipticPoint(Bpoint, pEllipticCv->pPoint, pEllipticCv);
	CopyEllipticPoint(ResElPoint, Bpoint, pEllipticCv);
    }
    else
    {
	CopyEllipticPoint(Bpoint, ResElPoint, pEllipticCv);
    }

    // CPCSP-7107 Если точка не является точкой порядка q (в случае кривой Эдвардса), приведение по модулю не является корректным
    //while (ncmp(Multiplier, pEllipticCv->q_32, pEllipticCv->dwModLen / sizeof(uint16_t)) == 1)
	//nsub0(Multiplier, pEllipticCv->q_32, pEllipticCv->dwModLen / sizeof(uint16_t));

    //Вычисляем кратную точку методом Горнера
    dRes &= GornerMult(pCallCtx, pEllipticCv, Multiplier, ResElPoint, Bpoint, pd_prms);

    DestroyEllipticPoint(pCallCtx, Bpoint);

    free(pd_prms);

    return dRes;
}


/*-------------------------------------------------------------------
Раздел 4
Вспомогательные Функции
---------------------------------------------------------------------*/

/*Удвоение точки на кривой, Z != 0*/

/*! \internal
* \ingroup grpEllipticCurve
* \brief Удвоение эллиптической точки
*
* \param Res [in/out]  Указатель на удвоенную эллиптическую точку.
* \param ElP_1 [in] Указатель на исходную эллиптическую точку.
* \param pEllipticCv [in] Указатель на структуру ELLIPTIC_CURVE.
* \param pd_prms [in] Указатель на вспомогательную структуру D_PARMS.
* \return TRUE в случае успеха, FALSE в случае ошибки.
*/
BOOL DoubleElPoint_Common(pCP_CALL_CTX pCallCtx, LPELLIPTIC_POINT Res,
    const LPELLIPTIC_POINT ElP_1,
    const LPELLIPTIC_CURVE pEllipticCv, pD_PARMS pd_prms)
{
    uint64_t *Z_Qv = NULL, *Lambda = NULL, *LambdaZ = NULL,
	*Minus_y2 = NULL, *Temp = NULL, *Temp_x3 = NULL;

    uint32_t SizeP, QW_modlen;
    BOOL dRes = TRUE;

    if (!pEllipticCv || !ElP_1 || !Res || !pd_prms)
	return FALSE;

    SizeP = pEllipticCv->dwModLen;
    QW_modlen = SizeP / sizeof(uint64_t);

    Z_Qv = pd_prms->dW; Lambda = pd_prms->dA; LambdaZ = pd_prms->dB;
    Minus_y2 = pd_prms->dX; Temp = pd_prms->dY; Temp_x3 = pd_prms->dZ;

    Z_Qv[QW_modlen] = Lambda[QW_modlen] = LambdaZ[QW_modlen] = Minus_y2[QW_modlen] = Temp_x3[QW_modlen] = 0;

    if (ElP_1->NullPoint)
    {
	if (Res != ElP_1)
	    CopyEllipticPoint(Res, ElP_1, pEllipticCv);
	return TRUE;
    }

    dRes &= MultModP_Common(pCallCtx, LambdaZ, ElP_1->y, ElP_1->z, pEllipticCv->p, SizeP);
    dRes &= AddModP_Common(LambdaZ, LambdaZ, LambdaZ, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Lambda, ElP_1->x, ElP_1->x, pEllipticCv->p, SizeP);
    dRes &= MultModP_DW_Common(pCallCtx, Lambda, Lambda, 3, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Z_Qv, ElP_1->z, ElP_1->z, pEllipticCv->p, SizeP);

    if (pEllipticCv->dwIsNotDwA)
	dRes &= MultModP_Common(pCallCtx, Z_Qv, Z_Qv, (uint64_t*)pEllipticCv->pa, pEllipticCv->p, SizeP);
    else
	dRes &= MultModP_DW_Common(pCallCtx, Z_Qv, Z_Qv, pEllipticCv->a, pEllipticCv->p, SizeP);

    if (pEllipticCv->sign_a)
	dRes &= SubModP_Common(Lambda, Lambda, Z_Qv, pEllipticCv->p, SizeP);
    else
	dRes &= AddModP_Common(Lambda, Lambda, Z_Qv, pEllipticCv->p, SizeP);

    dRes &= MultModP_Common(pCallCtx, Z_Qv, LambdaZ, LambdaZ, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Temp, Lambda, Lambda, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Temp, Temp, ElP_1->z, pEllipticCv->p, SizeP);
    dRes &= AddModP_Common(Minus_y2, ElP_1->x, ElP_1->x, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Minus_y2, Z_Qv, Minus_y2, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Temp_x3, Temp, Minus_y2, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Temp, Z_Qv, ElP_1->x, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Temp, Temp, Temp_x3, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Temp, Lambda, Temp, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Z_Qv, Z_Qv, LambdaZ, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Minus_y2, Z_Qv, ElP_1->y, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Res->y, Temp, Minus_y2, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Res->x, Temp_x3, LambdaZ, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Res->z, ElP_1->z, Z_Qv, pEllipticCv->p, SizeP);

    return dRes;
}

/*! \internal
* \ingroup grpECCMultiple
* \brief Проверка принадлежности точки эллиптической кривой.
*
* \param ElPoint [in]  Точка.
* \param pEllipticCv [in]  Указатель на структуру ELLIPTIC_CURVE.
* \return TRUE, если точка лежит на кривой, FALSE в противном случае.
*/
BOOL IsEllipticPoint_Common(pCP_CALL_CTX pCallCtx, const LPELLIPTIC_POINT ElPoint,
    const LPELLIPTIC_CURVE pEllipticCv)
{
    uint64_t *Temp1 = NULL, *Temp2 = NULL, *Temp3 = NULL;
    uint32_t SizeP, QW_modlen;
    unsigned N;
    BOOL dRes;

    if (!ElPoint || !pEllipticCv)
	return FALSE;

    if (ElPoint->NullPoint)
	return TRUE;

    SizeP = pEllipticCv->dwModLen;
    QW_modlen = SizeP / sizeof(uint64_t);
    N = SizeP * 2 / sizeof(uint32_t);


    Temp1 = (puint64_t)malloc(3 * SizeP);
    if (!Temp1)
	return FALSE;
    memset(Temp1, 0, 3 * SizeP);

    Temp2 = Temp1 + QW_modlen;
    Temp3 = Temp2 + QW_modlen;

    //Temp1 = y**2
    dRes = MultModP_Common(pCallCtx, Temp1, ElPoint->y, ElPoint->y, pEllipticCv->p, SizeP);

    //Temp1 = y**2 * z
    dRes &= MultModP_Common(pCallCtx, Temp1, Temp1, ElPoint->z, pEllipticCv->p, SizeP);

    //Temp2 = a*x
    if (pEllipticCv->dwIsNotDwA)
	dRes &= MultModP_Common(pCallCtx, Temp2, ElPoint->x, (uint64_t*)pEllipticCv->pa, pEllipticCv->p, SizeP);
    else
	dRes &= MultModP_DW_Common(pCallCtx, Temp2, ElPoint->x, pEllipticCv->a, pEllipticCv->p, SizeP);

    //Temp3 = b*z
    dRes &= MultModP_Common(pCallCtx, Temp3, pEllipticCv->b, ElPoint->z, pEllipticCv->p, SizeP);

    if (pEllipticCv->sign_a)
    {
	//Temp2 = b*z - a*x
	dRes &= SubModP_Common(Temp2, Temp3, Temp2, pEllipticCv->p, SizeP);
    }
    else
    {
	//Temp2 = b*z + a*x
	dRes &= AddModP_Common(Temp2, Temp2, Temp3, pEllipticCv->p, SizeP);
    }

    //Temp2 = z**2
    dRes &= MultModP_Common(pCallCtx, Temp3, ElPoint->z, ElPoint->z, pEllipticCv->p, SizeP);

    //Temp2 = (b*z + a*x)z**2
    dRes &= MultModP_Common(pCallCtx, Temp2, Temp3, Temp2, pEllipticCv->p, SizeP);

    //Temp3 = x**2
    dRes &= MultModP_Common(pCallCtx, Temp3, ElPoint->x, ElPoint->x, pEllipticCv->p, SizeP);

    //Temp3 = x**3
    dRes &= MultModP_Common(pCallCtx, Temp3, Temp3, ElPoint->x, pEllipticCv->p, SizeP);

    //Temp2 = (b*z + a*x)z**2 + x**3
    dRes &= AddModP_Common(Temp2, Temp2, Temp3, pEllipticCv->p, SizeP);

    if (dRes && uCMP(Temp1, Temp2, 2 * N / sizeof(uint64_t)) == 0)
    {
	free(Temp1);
	return TRUE;
    }

    free(Temp1);
    return FALSE;
}

/*! \internal
* \ingroup grpECCAdd
* \brief Сложение точек на кривой, обе точки должны быть ненулевыми,
* \param Res [out]  Указатель на сумму.
* \param ElP_1 [in]  Указатель на эллиптическую точку - слагаемое.
* \param ElP_2 [in] Указатель на эллиптическую точку - слагаемое.
* \param pEllipticCv [in] Указатель на структуру ELLIPTIC_CURVE.
* \param pd_prms [in] Указатель на вспомогательную структуру D_PARMS.
* \return TRUE в случае успеха, FALSE в случае ошибки.
*/
BOOL AddElPoints_Common(pCP_CALL_CTX pCallCtx, LPELLIPTIC_POINT Res,
    const LPELLIPTIC_POINT ElP_1, const LPELLIPTIC_POINT ElP_2,
    const LPELLIPTIC_CURVE pEllipticCv, pD_PARMS pd_prms)
{
    uint64_t *Z_Qv = NULL, *Lambda = NULL, *LambdaZ = NULL,
	*Minus_y2 = NULL, *Temp = NULL, *Temp_x3 = NULL;
    uint32_t SizeP;
    BOOL dRes = TRUE;
    uint32_t QW_modlen;

    if (!Res || !ElP_1 || !ElP_2 || !pEllipticCv || !pd_prms)
	return FALSE;

    SizeP = pEllipticCv->dwModLen;
    QW_modlen = SizeP / sizeof(uint64_t);

    Z_Qv = pd_prms->dW; Lambda = pd_prms->dA; LambdaZ = pd_prms->dB;
    Minus_y2 = pd_prms->dX; Temp = pd_prms->dY; Temp_x3 = pd_prms->dZ;

    Z_Qv[QW_modlen] = Lambda[QW_modlen] = LambdaZ[QW_modlen]= Minus_y2[QW_modlen] = Temp_x3[QW_modlen] = 0;

    if (ElP_1->NullPoint) {
	CopyEllipticPoint(Res, ElP_2, pEllipticCv);
	return TRUE;
    }

    if (ElP_2->NullPoint) {
	CopyEllipticPoint(Res, ElP_1, pEllipticCv);
	return TRUE;
    }

    if (ElP_1->PointType != ElP_2->PointType || ElP_1->PointType != 0)
	return FALSE;

    dRes &= MultModP_Common(pCallCtx, Lambda, ElP_1->y, ElP_2->z, pEllipticCv->p, SizeP); //y1z2
    dRes &= MultModP_Common(pCallCtx, LambdaZ, ElP_1->x, ElP_2->z, pEllipticCv->p, SizeP); //x1z2
    dRes &= MultModP_Common(pCallCtx, Temp, ElP_2->x, ElP_1->z, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Z_Qv, Temp, LambdaZ, pEllipticCv->p, SizeP); //v
    dRes &= MultModP_Common(pCallCtx, Temp, ElP_2->y, ElP_1->z, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Temp, Temp, Lambda, pEllipticCv->p, SizeP); //u

    Res->NullPoint = FALSE;

    if (n_is_zero64(Z_Qv, SizeP / sizeof(uint64_t)))
    {
	if (n_is_zero64(Temp, SizeP / sizeof(uint64_t)))
	    return DoubleElPoint_Common(pCallCtx, Res, ElP_1, pEllipticCv, pd_prms);
	else
	    Res->NullPoint = TRUE;
    }

    dRes &= MultModP_Common(pCallCtx, Temp_x3, ElP_1->z, ElP_2->z, pEllipticCv->p, SizeP); //z1z2
    dRes &= MultModP_Common(pCallCtx, Minus_y2, Z_Qv, Z_Qv, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, LambdaZ, Minus_y2, LambdaZ, pEllipticCv->p, SizeP); // LambdaZ = R, x1z2 забыли
    dRes &= MultModP_Common(pCallCtx, Minus_y2, Minus_y2, Z_Qv, pEllipticCv->p, SizeP); //Minus_y2 = v^3, v^2 забыли
    dRes &= MultModP_Common(pCallCtx, Res->z, Temp_x3, Minus_y2, pEllipticCv->p, SizeP); //z3
    dRes &= MultModP_Common(pCallCtx, Res->y, Temp, Temp, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Res->x, Res->y, Temp_x3, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Res->x, Res->x, Minus_y2, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Res->x, Res->x, LambdaZ, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Res->x, Res->x, LambdaZ, pEllipticCv->p, SizeP); //A
    dRes &= SubModP_Common(Res->y, LambdaZ, Res->x, pEllipticCv->p, SizeP);
    dRes &= MultModP_Common(pCallCtx, Res->y, Res->y, Temp, pEllipticCv->p, SizeP); //u(R-A)
    dRes &= MultModP_Common(pCallCtx, Temp, Minus_y2, Lambda, pEllipticCv->p, SizeP);
    dRes &= SubModP_Common(Res->y, Res->y, Temp, pEllipticCv->p, SizeP); //y3
    dRes &= MultModP_Common(pCallCtx, Res->x, Res->x, Z_Qv, pEllipticCv->p, SizeP); //x3

    Res->PointType = 0;

    return dRes;
}
