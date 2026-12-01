#include "eke_example.h"
//#include "CSP/src/include/callctx.h"
#include "platformstream.h"
#include "EasyArithm.h"

//----------------------------------------------------------
//Вспомогательные функции
//----------------------------------------------------------
static int ucmp_64(uint64_t M1, uint64_t M2)
{
    if (M1 > M2) return (uint32_t)1;
    if (M1 < M2) return (uint32_t)(-1);
    return 0;
}

BOOL n_is_zero(uint32_t *A, int N)
{
    int i;
    N /= 2;
    for (i = N - 1; i >= 0; i--)
	if (A[i]) return FALSE;
    return TRUE;
}

BOOL n_is_zero64(uint64_t * A, int N)
{
    int i;
    for (i = N - 1; i >= 0; i--)
	if (A[i]) return FALSE;
    return TRUE;
}

int uCMP(const uint64_t *pR, uint64_t *pM, int64_t n)
{
    if (n == 1) return ucmp_64(pR[0], pM[0]);
    n--;
    while (n >= 0) {
	if (pR[n] == pM[n])
	    n--;
	else
	    return (pR[n] > pM[n]) ? +1 : -1;
    }
    return 0;
}

int ncmp(uint32_t *A, uint32_t *B, int N)
{
    N = N / 2 - 1;
    while (N >= 0) {
	if (A[N] == B[N])
	    N--;
	else
	    return A[N]>B[N] ? +1 : -1;
    }
    return 0;
}

static int CMP(const BYTE *pR, const BYTE *pM, int64_t n)
{
    n--;
    while (n >= 0) {
	if (pR[n] == pM[n])
	    n--;
	else
	    if (pR[n] > pM[n]) return 1; else return -1;
    }
    return 0;
}

int find_last_nonzero64(uint64_t * A, int N)
{
    for (N--; N >= 0 && A[N] == 0; N--);
    return N;

}

int FindLastNonZeroByte(BYTE *a, int len)
{
    int i;

    for (i = len - 1; i >= 0; i--)
	if (a[i])
	    return i;

    return -1;
}

static int FindHiBit(uint32_t dwDW)
{
    int r = 0;

    if (dwDW == 0)
	return -1;

    if (dwDW & 0xffff0000) { dwDW >>= 16;  r |= 16; }
    if (dwDW & 0x0000ff00) { dwDW >>= 8;  r |= 8; }
    if (dwDW & 0x000000f0) { dwDW >>= 4;   r |= 4; }
    if (dwDW & 0x0000000c) { dwDW >>= 2;   r |= 2; }
    if (dwDW & 0x00000002) { r |= 1; }

    return r;
}

static void ShiftRight(uint32_t* u, uint32_t* a, int s, int len)
{
    int i;
    if (s > 0) {
	for (i = 0; i < len - 1; i++) {
	    u[i] = (a[i] >> s | a[i + 1] << (32 - s));
	}
	u[len - 1] = a[len - 1] >> s;
    }
    if (s == 0) {
	for (i = 0; i < len; i++) {
	    u[i] = a[i];
	}
    }
}

int ShiftLeft(uint32_t *u, uint32_t *a, int s, int len)
{
    int i;
    if (s>0) {
	u[len] = a[len - 1] >> (32 - s);
	for (i = len - 1; i>0; i--) {
	    u[i] = (a[i] << s | a[i - 1] >> (32 - s));
	}
	u[0] = a[0] << s;
    }
    else {
	for (i = 0; i<len; i++) {
	    u[i] = a[i];
	}
	u[len] = 0;
    }
    return TRUE;
}

void
BigAdd(const uint32_t *pBuffer1, const uint32_t *pBuffer2, uint32_t *pResBuf, uint32_t dwLen)
{
    uint32_t dwCount;
    if (!pBuffer1 || !pBuffer2 || !pResBuf)
	return;
    for (dwCount = 0; dwCount<dwLen / sizeof(uint32_t); dwCount++)
	pResBuf[dwCount] = pBuffer1[dwCount] + pBuffer2[dwCount];
    return;
}

void
Excl_OR_Add(const uint32_t *pBuffer1, const uint32_t *pBuffer2, uint32_t *pResBuf, uint32_t dwLen)
{
    uint32_t dwCount;
    if (!pBuffer1 || !pBuffer2 || !pResBuf)
	return;
    for (dwCount = 0; dwCount<dwLen / sizeof(uint32_t); dwCount++)
	pResBuf[dwCount] = pBuffer1[dwCount] ^ pBuffer2[dwCount];
    return;
}

//----------------------------------------------------------
//Операции без модуля
//----------------------------------------------------------
static BOOL Sub(uint32_t * Res, const uint32_t * A, const uint32_t * B, uint32_t dwModLen, uint32_t *Car)
{
    uint32_t Dw_len = dwModLen / sizeof(uint32_t);
    uint64_t Curr = 0x0000000100000000;
    uint32_t Carry = 0;
    uint32_t i;

    if (!Res || !A || !B)
	return FALSE;

    for (i = 0; i < Dw_len; i++)
    {
	if ((A[i] >= Carry) && ((A[i] - Carry) >= B[i]))
	{
	    Res[i] = A[i] - Carry - B[i];
	    Carry = 0;
	}
	else
	{
	    Res[i] = (uint32_t)(Curr + (uint64_t)A[i] - (uint64_t)Carry - (uint64_t)B[i]);
	    if (i == (Dw_len - 1))
		if (Car && (*Car))
		    *Car = *Car - 1;
	    Carry = 1;
	}
    }

    return TRUE;
}

uint32_t nsub(uint32_t *Res, const uint32_t *A, const uint32_t *B, int N){

    uint32_t Carry = 0xFFFFFFFF;

    Sub(Res, A, B, N * sizeof(uint32_t) / 2, &Carry);

    return (0xFFFFFFFF - Carry);
}

uint32_t nsub0(uint32_t *A, uint32_t *B, int N)
{
    return nsub(A, A, B, N);
}

static BOOL Sub_64(uint64_t * Res, const uint64_t * A, const uint64_t * B, uint32_t dwModLen, uint32_t *Car)
{
    uint32_t *Res_dw = NULL, *A_dw = NULL, *B_dw = NULL;
    uint32_t Qw_len = dwModLen / sizeof(uint64_t);
    uint32_t Dw_len = dwModLen / sizeof(uint32_t);
    BOOL dRes;

    if (!Res || !A || !B)
	return FALSE;

    Res_dw = (uint32_t*)malloc(3 * (dwModLen));
    if (!Res_dw) return FALSE;

    A_dw = Res_dw + Dw_len;
    B_dw = A_dw + Dw_len;

    dwtoqw_buf(A_dw, A, Qw_len);
    dwtoqw_buf(B_dw, B, Qw_len);

    dRes = Sub(Res_dw, A_dw, B_dw, dwModLen, Car);

    qwtodw_buf(Res, Res_dw, Dw_len);

    free(Res_dw);
    return dRes;

}

uint64_t nsub_64(uint64_t *R, const uint64_t *A, const uint64_t *B, size_t N){

    uint32_t Carry = 0xFFFFFFFF;

    Sub_64(R, A, B, (uint32_t)(N * sizeof(uint64_t)), &Carry);

    return (uint64_t)(0xFFFFFFFF - Carry);
}

uint64_t nsub0_64(uint64_t * A, uint64_t * B, size_t  N){

    return nsub_64(A, A, B, N);
}




static BOOL Add(uint32_t * Res, const uint32_t * A, const uint32_t * B, uint32_t dwModLen, uint32_t *Car)
{
    uint32_t Dw_len = dwModLen / sizeof(uint32_t);
    uint64_t Curr;
    uint32_t Carry = 0;
    uint32_t i;

    if (!Res || !A || !B)
	return FALSE;

    for (i = 0; i < Dw_len; i++)
    {
	Curr = ((uint64_t)A[i] + (uint64_t)B[i] + (uint64_t)Carry);
	Res[i] = (uint32_t)Curr;
	Carry = (uint32_t)((Curr & 0xFFFFFFFF00000000) >> 32);
    }

    if (Car)
	*Car = Carry;

    return TRUE;
}

uint32_t nadd(uint32_t *Res, const uint32_t *A, const uint32_t *B, int N){

    uint32_t Carry = 0;

    Add(Res, A, B, N * sizeof(uint32_t) / 2, &Carry);

    return (uint64_t)Carry;
}

uint32_t nadd0(uint32_t *A, uint32_t *B, int N){

    return nadd(A, A, B, N);

}


static BOOL Add_64(uint64_t * Res, const uint64_t * A, const uint64_t * B, uint32_t dwModLen, uint32_t *Car){
    uint32_t *Res_dw = NULL, *A_dw = NULL, *B_dw = NULL;
    uint32_t Qw_len = dwModLen / sizeof(uint64_t);
    uint32_t Dw_len = dwModLen / sizeof(uint32_t);
    BOOL dRes;

    if (!Res || !A || !B)
	return FALSE;

    Res_dw = (uint32_t*)malloc(3 * dwModLen);
    if (!Res_dw)
	return FALSE;

    A_dw = Res_dw + Dw_len;
    B_dw = A_dw + Dw_len;

    dwtoqw_buf(A_dw, A, Qw_len);
    dwtoqw_buf(B_dw, B, Qw_len);

    dRes = Add(Res_dw, A_dw, B_dw, dwModLen, Car);

    qwtodw_buf(Res, Res_dw, Dw_len);

    free(Res_dw);
    return dRes;
}

uint64_t nadd_64(uint64_t *R, const uint64_t *A, const uint64_t *B, size_t N)
{
    uint32_t Carry = 0;

    Add_64(R, A, B, (uint32_t)(N * sizeof(uint64_t)), &Carry);

    return (uint64_t)Carry;
}

uint64_t nadd0_64(uint64_t * A, uint64_t * B, size_t  N){

    return nadd_64(A, A, B, N);

}

static BOOL Mult(uint32_t * Res, const uint32_t * A, uint32_t B, uint32_t dwModLen)
{
    uint32_t Dw_len = dwModLen / sizeof(uint32_t);
    uint32_t i, Carry = 0;
    uint64_t Curr;

    if (!Res || !A)
	return FALSE;

    if (!B)
    {
	memset(Res, 0, dwModLen + sizeof(uint32_t));
	return TRUE;
    }

    for (i = 0; i < Dw_len; i++)
    {
	Curr = ((uint64_t)A[i] * (uint64_t)B + (uint64_t)Carry);
	Res[i] = (uint32_t)(Curr & 0x00000000FFFFFFFF);
	Carry = (uint32_t)((Curr & 0xFFFFFFFF00000000) >> 32);
    }
    Res[Dw_len] = Carry;
    return TRUE;
}

static BOOL Mult_64(uint64_t * Res, const uint64_t * A, uint32_t B, uint32_t dwModLen)
{
    uint32_t *Buf = NULL, *A_dw = NULL;
    uint32_t Qw_len = dwModLen / sizeof(uint64_t);
    uint32_t Dw_len = dwModLen / sizeof(uint32_t);
    BOOL dRes = TRUE;

    if (!Res || !A)
	return FALSE;

    if (!B)
    {
	memset(Res, 0, dwModLen + sizeof(uint64_t));
	return TRUE;
    }

    Buf = (uint32_t*)malloc(2 * dwModLen + sizeof(uint64_t));
    if (!Buf)
	return FALSE;

    A_dw = Buf + Dw_len + 2;

    Buf[Dw_len + 1] = 0;

    dwtoqw_buf(A_dw, A, Qw_len);

    dRes &= Mult(Buf, A_dw, B, dwModLen);

    qwtodw_buf(Res, Buf, Dw_len + 2);

    free(Buf);

    return dRes;
}


BOOL ndiv64(pCP_CALL_CTX pCallCtx, uint64_t * qv, uint64_t * rv, uint64_t * a, uint64_t * b, int  Nq, int  Na, int Nb)
{

    uint32_t *qv_dw = NULL, *rv_dw = NULL, *a_dw = NULL, *b_dw = NULL;
    int lena = Na * sizeof(uint64_t), lenb = Nb * sizeof(uint64_t), lenq = Nq * sizeof(uint64_t);
    int Nq_dw = lenq / sizeof(uint32_t), Na_dw = lena / sizeof(uint32_t), Nb_dw = lenb / sizeof(uint32_t);
    BOOL dRes;

    if (!a || !b)
	return FALSE;

    if (!qv && !rv)
	return FALSE;

    if (n_is_zero64(b, Nb))
	return FALSE;

    a_dw = (uint32_t*)malloc(lena + lenb);
    if (!a_dw)
	return FALSE;
    b_dw = a_dw + Na_dw;

    if (qv)
    {
	qv_dw = (uint32_t*)malloc(lenq);
	if (!qv_dw)
	{
	    dRes = FALSE;
	    goto DONE;
	}
    }

    if (rv)
    {
	rv_dw = (uint32_t*)malloc(lenb);
	if (!rv_dw)
	{
	    dRes = FALSE;
	    goto DONE;
	}
    }

    dwtoqw_buf(a_dw, a, Na);
    dwtoqw_buf(b_dw, b, Nb);

    dRes = nt_div32(pCallCtx, qv_dw, rv_dw, a_dw, b_dw, Nq_dw * 2, Na_dw * 2, Nb_dw * 2);

    if (qv) qwtodw_buf(qv, qv_dw, Nq_dw);
    if (rv) qwtodw_buf(rv, rv_dw, Nb_dw);

DONE:
    free(a_dw);
    free(qv_dw);
    free(rv_dw);

    return dRes;
}

// Nq, Na, Nb - длины в word-ах
static BOOL nt_div32_normalized(uint32_t * qv, uint32_t * rv, uint32_t * a, uint32_t * b, int  Nq, int  Na, int  Nb)
{
    BYTE *A = NULL, *B = NULL, *Qv = NULL, *Qv_ = NULL, *Rv = NULL, *buf = NULL, *pointA = NULL, *pointQv = NULL;
    uint32_t *rv_1 = NULL, *b_dw = NULL;
    uint32_t Carry = 0;
    int lena = Na * sizeof(uint32_t) / 2, lenb = Nb * sizeof(uint32_t) / 2, lenq = Nq * sizeof(uint32_t) / 2;
    int LastRv, LastB, count, i;
    BOOL dRes = TRUE;
    BOOL bAdditionalZeroInCMP = FALSE;

    rv_1 = (uint32_t*)malloc(2 * (lenb + sizeof(uint32_t)));
    if (!rv_1)
    {
	dRes = FALSE;
	goto DONE;
    }
    b_dw = rv_1 + Nb / 2 + 1;

    A = (BYTE*)malloc(lena); //делимое
    if (!A)
    {
	dRes = FALSE;
	goto DONE;
    }

    if (qv)
    {
	Qv = (BYTE*)malloc(2 * lenq);//частное
	if (!Qv)
	{
	    dRes = FALSE;
	    goto DONE;
	}
	Qv_ = Qv + lenq;
    }

    B = (BYTE*)malloc(3 * lenb); //делитель
    if (!B)
    {
	dRes = FALSE;
	goto DONE;
    }
    Rv = B + lenb;//остаток
    buf = Rv + lenb;

    memset(Rv, 0, lenb);

    htolel_dwbuf(A, a, Na / 2);
    htolel_dwbuf(B, b, Nb / 2);

    LastB = FindLastNonZeroByte(B, lenb);
    LastRv = FindLastNonZeroByte(A, lena);

    // 1) проверяем, что длина делимого (в байтах) больше длины делителя.
    //    Если это не так, то делимое и является остатком.
    //    LastRv - количество ненулевых байтов делимого.
    //    LastB  - количество ненулевых байтов делителя.
    //    count содержит количество оставшихся младших байт делимого A,
    //    которые на каждой следующей итерации цикла 3) копируются в Rv.
    count = LastRv - LastB;

    if (count < 0){
	if (qv) memset(qv, 0, lenq);
	if (rv)
	{
	    memcpy(Rv, A, LastRv + 1);
	    letohl_dwbuf(rv, Rv, Nb / 2, Nb * 2);
	}
	dRes = TRUE;
	goto DONE;
    }

    // 2) Копируем старшие LastB + 1 байт делимого в Rv
    // Rv предназначена для хранения той части делимого A,
    // которая делится на каждой следующей операции деления,
    // как при делении в столбик.
    // При завершении работы алгоритма в Rv останется остаток.
    memcpy(Rv, A + LastRv - LastB, LastB + 1);

    // pointA указывает на скопированную часть делимого
    // в области памяти самого делимого.
    // Далее, pointA будет использоваться для
    // дополнения делимого Rv следующими байтами делимого A
    // (в сторону младших байт).
    pointA = A + LastRv - LastB;

    // в Qv будет побайтово записываться частное,
    // начиная со старшего байта (последнего в Little Endian).
    // pointQv - указатель на позицию, куда записывается
    // следующий байт частного.
    if (qv) pointQv = Qv;

    // Используется следующий алгоритм :
    //
    //    В Rv хранится старшая часть делимого,
    //    которая на каждой итерации цикла в случае,
    //    если она больше делителя, делится на него.
    //
    //    Если в начале новой итерации длина делимого Rv
    //    меньше длины делителя B, то делимое Rv дополняется 
    //    следующими байтами делимого A до длины, равной 
    //    длине делителя B, а в частное Qv дописывается
    //    такое количество нулей, сколько было добавлено байт
    //    в делимое Rv.
    while (count >= 0)
    {
	bAdditionalZeroInCMP = FALSE;

	// Определяем количество байт в делимом Rv.
	LastRv = FindLastNonZeroByte(Rv, lenb);
	memset(buf, 0, lenb);

	// Сравниваем количество байт в делимом Rv
	// и делителе B.
	if (LastRv < LastB)
	{
	    // Проверяем, что в делимом A еще есть байты,
	    // которые можно добавить к делимому Rv.
	    // count как раз содержит количество нерассмотренных байт
	    // делимого A.
	    if (count >= (LastB - LastRv)){
		// Уменьшаем количество нерассмотренных байт делимого А
		// на количество байт, которым дополняется делимое Rv,
		// чтобы быть равным по длине делителю B
		count = count - LastB + LastRv;

		// Смещаем указатель на копируемые байты делимого A
		// в делимое Rv (смещаем в сторону младших байт делимого A).
		pointA = pointA - LastB + LastRv;

		// Формируем дополненное делимое Rv:
		// 
		// копируем в начало временного буфера buf
		// добавляемые из делимого A байты
		// в количестве (LastB - LastRv).
		memcpy(buf, pointA, LastB - LastRv);
		// за добавленными байтами
		// размещаем дополняемые байты из Rv. 
		memcpy(buf + LastB - LastRv, Rv, LastRv + 1);
		// копируем дополненное делимое в Rv
		memcpy(Rv, buf, lenb);

		// Дополняем частное Qv нулями в количестве
		// скопированных из делимого A в делимое Rv байт.
		if (qv)
		{
		    memset(pointQv, 0, LastB - LastRv - 1);
		    pointQv = pointQv + LastB - LastRv - 1;
		}
		// Теперь количество байт в делимом Rv и делителе B одинаково.
		LastRv = LastB;
		memset(buf, 0, lenb);

		// После дополнения делимого Rv до длины делителя B,
		// абсолютное значение Rv все равно может быть меньше
		// значения делителя, тогда в делимое Rv нужно будет
		// добавить еще один знак из делимого A и вместе с этим
		// добавить нулевой байт в частное Qv. Для запоминания
		// этого факта и нужна эта метка.
		bAdditionalZeroInCMP = TRUE;
	    }
	    // Завершающий этап.
	    // В случае, если делимое A не содержит количество
	    // нерассмотренных байт, достаточное для того, чтобы
	    // дополнить делимое Rv до длины делителя B.
	    else
	    {
		// Дополняем частное Qv нулями в количестве
		// нерассмотренных байт делимого A.
		if (qv)
		{
		    memset(pointQv, 0, count);
		    pointQv = pointQv + count;
		}

		// Дополняем делимое Rv оставшимися нерассмотренными
		// байтами делимого A.
		// Но т.к. длина делимого Rv меньше длины B,
		// теперь в Rv содержится итоговый остаток.
		memcpy(buf, pointA - count, count);
		memcpy(buf + count, Rv, LastRv + 1);
		memcpy(Rv, buf, lenb);

		// Копируем итоговый остаток в rv
		// и выходим из цикла.
		letohl_dwbuf(rv, Rv, Nb / 2, Nb * 2);
		count = 0;
		break;
	    }
	}
	// В случае если абсолютная величина
	// делимого Rv меньше делителя B
	// и еще не все байты делимого A рассмотрены
	// дополняем делимое Rv следующим байтом делимого A.
	if (CMP(Rv, B, lenb) < 0)
	{
	    // Проверяем, что еще есть не рассмотренные байты из делимого A.
	    if (count >= 1){

		// Уменьшаем количество не рассмотренных байт из A на 1 
		// и сохраняем добавляемый байт из делимого A
		// во временном буфере buf в качестве младшего байта.
		count = count - 1;
		memcpy(buf, pointA - 1, 1);
		pointA = pointA - 1;

		// Если данный добавляемый байт не помещается
		// в область памяти, выделенную под хранение Rv,
		// то копируем старший байт из Rv (последний байт 
		// в Little Endian) в переменную Carry.
		if (LastRv + 2 > lenb)
		{
		    Carry = Rv[LastRv];

		    // Если старший байт из Rv не помещается,
		    // то копируем во временный буфер buf 
		    // все байты из Rv кроме старшего.
		    memcpy(buf + 1, Rv, LastRv);

		}
		else
		{
		    // Если старший байт из Rv помещается,
		    // то копируем во временный буфер buf 
		    // все байты из Rv.
		    memcpy(buf + 1, Rv, LastRv + 1);
		}
		// Копируем новое сформированное значение делимого Rv
		// из временного буфера.
		memcpy(Rv, buf, lenb);

		// P.S. Похоже, что ошибка здесь
		// После добавление байта из делимого A
		// в делимое/остаток Rv, если делимое Rv 
		// дополнялось до длины делителя Qv, нужно
		// добавить ноль в результирующее частное.
		if (qv && bAdditionalZeroInCMP) {
		    memset(pointQv, 0, 1);
		    pointQv = pointQv + 1;
		}
	    }
	}
	// (*) Копируем содержимое Rv как итоговый остаток
	letohl_dwbuf(rv, Rv, Nb / 2, Nb * 2);
	if (qv) pointQv[0] = 0;
	// Если старший байт из делимого Rv 
	// не поместился при дополнении делимого Rv 
	// байтом из делимого A.
	if (Carry){
	    // Умножаем делитель B
	    // на непоместившийся старший байт Carry.
	    dRes &= Mult(b_dw, b, Carry, lenb);
	    // Сохраняем непоместившийся старший байт Carry
	    // в текущий записываемый байт частного Qv.
	    if (qv) pointQv[0] = (BYTE)Carry;
	    // Сохраняем содержимое итогового остатка,
	    // скопированного на шаге (*) в буфер rv_1.
	    memcpy(rv_1, rv, lenb);
	    // Записываем непоместившийся байт Carry
	    // сразу после сохраненного в rv_1 остатка,
	    // т.е. Carry выступает в качестве старшего байта.
	    rv_1[Nb / 2] = Carry;
	    // Вычитаем из значения 
	    //
	    //          |остаток rv_1|непоместившийся байт Carry|
	    //          ^                                       ^
	    //    младший байт                            старший байт
	    //
	    // Величину
	    //
	    //         b (делитель) * Carry (непоместившийся в делимом Rv байт)
	    //
	    // где lenb - длина делителя b в байтах.
	    dRes &= Sub(rv_1, rv_1, b_dw, lenb + sizeof(uint32_t), NULL);
	    // Копируем результат вычитания
	    // в качестве значения остатка в rv
	    memcpy(rv, rv_1, lenb);
	    // Обновляем перенесенный из делимого Rv байт
	    // значением - старшим байтом из результата вычитания из rv_1.
	    Carry = rv_1[Nb / 2];
	}
	// Пока абсолютная величина остатка rv
	// больше величины делителя b
	// или
	// значение перенесенного байта Carry еще не обнулилось,
	// т.е. длина делимого |rv|Carry| еще больше длины делителя b.
	while ((ncmp(rv, b, Nb) >= 0) || (Carry)){
	    // Вычитаем из делимого |rv|Carry| делитель b
	    // и увеличиваем текущее записываемое значение
	    // байта частного Qv на 1.
	    dRes &= Sub(rv, rv, b, lenb, &Carry);
	    if (qv) pointQv[0] += 1;
	}
	// Обновляем значение делимого/остатка Rv
	// величиной делимого/остатка rv,
	// полученного после многкратного вычитания 
	// делителя b.
	htolel_dwbuf(Rv, rv, Nb / 2);
	// Переходим к записи следующего байта частного Qv.
	if (qv) pointQv = pointQv + 1;
	// Если к настоящему моменту рассмотрены все байты делимого A,
	// то в rv хранится итоговый остаток,
	// а в Qv итоговое частное (в Big Endian).
	if (count == 0)
	    break;
    }
    //перевернуть QV
    if (qv)
    {
	memset(Qv_, 0, lenq);

	for (i = 0; i < pointQv - Qv; i++)
	    Qv_[i] = (pointQv - 1 - i)[0];

	letohl_dwbuf(qv, Qv_, Nq / 2, Nq * 2);
    }
DONE:
    free(Qv);
    free(B);
    free(A);
    free(rv_1);
    return dRes;
}

// Nq, Na, Nb - длины в word-ах
uint32_t nt_div32(pCP_CALL_CTX pCallCtx, uint32_t* qv, uint32_t* rv, uint32_t* a, uint32_t* b, int  Nq, int  Na, int  Nb)
{
    uint32_t* a_norm = a, * b_norm = b, * rv_norm = rv;
    int Na_dw = Na / 2, Nb_dw = Nb / 2;
    UNUSED(pCallCtx);

    if (!a || !b)
	return FALSE;

    if (!qv && !rv)
	return FALSE;

    BOOL with_rv = TRUE;
    if (!rv) {
	rv_norm = rv = (uint32_t*)malloc((size_t)Nb_dw * sizeof(uint32_t));
	if (!rv)
	    return FALSE;
	with_rv = FALSE;
    }

    int b_hi_bit = -1;
    while (Nb_dw >= 1 && (b_hi_bit = FindHiBit(b[Nb_dw - 1])) == -1) {
	rv[Nb_dw - 1] = 0;
	Nb_dw--;
    }
    if (Nb_dw == 0)
	return FALSE;

    int shift = 31 - b_hi_bit;
    if (shift) {
	a_norm = (uint32_t*)malloc(((size_t)Na_dw + 1 + Nb_dw + 1 + Nb_dw + 1) * sizeof(uint32_t));
	if (!a_norm)
	    return FALSE;
	b_norm = a_norm + Na_dw + 1;
	rv_norm = b_norm + Nb_dw + 1;

	ShiftLeft(a_norm, a, shift, Na_dw);
	ShiftLeft(b_norm, b, shift, Nb_dw);
	Na_dw++;
    }

    BOOL dRes = nt_div32_normalized(qv, rv_norm, a_norm, b_norm, Nq, Na_dw * 2, Nb_dw * 2);

    if (shift) {
	ShiftRight(rv, rv_norm, shift, Nb_dw);
	free(a_norm);
    }

    if (!with_rv) {
	free(rv);
	rv = NULL;
    }
    return dRes;
}

void nintassign(uint32_t *Dest, uint32_t Source, int N)
{
    Dest[0] = Source;
    memset(&Dest[1], 0, 2 * (N - 2));
}

void nintassign64(uint64_t *Dest, uint64_t Source, int N)
{
    Dest[0] = Source;
    memset(&Dest[1], 0, (sizeof(uint64_t)*(N - 1)));
}



//----------------------------------------------------------
//Операции по модулю
//----------------------------------------------------------
BOOL EuclidInversModP_64(pCP_CALL_CTX pCallCtx, uint64_t *InversA, const uint64_t *A, uint64_t *P, uint32_t n)
{
    uint64_t *C = NULL, *B = NULL, *Q = NULL, *R = NULL, *Prev1 = NULL, *Prev2 = NULL; //Делимое, делитель, частное, остаток, два значения стека для обратного хода
    uint32_t SizeP = n * sizeof(uint64_t); //Длина модуля в байтах
    BOOL dRes = TRUE;
    int sign = 0;

    if (!A || !InversA || !P)
	return FALSE;

    C = (puint64_t)malloc(6 * SizeP);
    if (!C)
	return FALSE;
    memset(C, 0, 6 * SizeP);

    B = C + n;
    Q = B + n;
    R = Q + n;
    Prev1 = R + n;
    Prev2 = Prev1 + n;
    Prev1[0] = 1;

    memcpy(C, P, SizeP);
    memcpy(B, A, SizeP);

    dRes &= ndiv64(pCallCtx, Q, R, C, B, n, n, n);
    memcpy(InversA, Prev1, SizeP);

    while (!n_is_zero64(R, n))
    {
	dRes &= MultModP_Common(pCallCtx, InversA, Q, Prev1, P, SizeP);
	dRes &= AddModP_Common(InversA, InversA, Prev2, P, SizeP);
	memcpy(Prev2, Prev1, SizeP);
	memcpy(Prev1, InversA, SizeP);
	sign = !sign;
	memcpy(C, B, SizeP);
	memcpy(B, R, SizeP);
	dRes &= ndiv64(pCallCtx, Q, R, C, B, n, n, n);
    }

    if (sign == 1)
	dRes &= SubModP_Common(InversA, P, InversA, P, SizeP);

    free(C);
    return dRes;
}

BOOL SubModP_Common(uint64_t * Res, uint64_t * A, uint64_t * B, uint64_t * P, uint32_t dwModLen)
{
    uint32_t Qw_len = dwModLen / sizeof(uint64_t);
    BOOL dRes = TRUE;

    if (!A || !B || !P || !Res)
	return FALSE;

    if (uCMP(A, B, Qw_len) >= 0){
	dRes &= Sub_64(Res, A, B, dwModLen, NULL);
	dRes &= ndiv64(NULL, NULL, Res, Res, P, Qw_len, Qw_len, Qw_len);
    }
    else
    {
	dRes &= Sub_64(Res, B, A, dwModLen, NULL);
	dRes &= ndiv64(NULL, NULL, Res, Res, P, Qw_len, Qw_len, Qw_len);
	dRes &= Sub_64(Res, P, Res, dwModLen, NULL);
    }
    return dRes;
}

BOOL AddModP_Common(uint64_t * Res, uint64_t * A, uint64_t * B, uint64_t * P, uint32_t dwModLen)
{

    uint32_t *A_dw = NULL, *P_dw = NULL, *B_dw = NULL, *Res_dw = NULL;
    uint32_t Qw_len = dwModLen / sizeof(uint64_t);
    uint32_t Dw_len = dwModLen / sizeof(uint32_t);
    BOOL dRes;

    if (!A || !B || !P || !Res)
	return FALSE;

    Res_dw = (uint32_t*)malloc(4 * dwModLen);
    if (!Res_dw)
	return FALSE;

    A_dw = Res_dw + Dw_len;
    B_dw = A_dw + Dw_len;
    P_dw = B_dw + Dw_len;

    dwtoqw_buf(A_dw, A, Qw_len);
    dwtoqw_buf(B_dw, B, Qw_len);
    dwtoqw_buf(P_dw, P, Qw_len);

    dRes = AddModP_32bit(Res_dw, A_dw, B_dw, P_dw, Dw_len);

    qwtodw_buf(Res, Res_dw, Dw_len);

    free(Res_dw);
    return dRes;

}


BOOL AddModP_32bit(uint32_t *Res, uint32_t *A, uint32_t *B, uint32_t *P, uint32_t n)
{
    uint32_t *Res_len = NULL;
    uint32_t len = n * sizeof(uint32_t);
    uint32_t Carry = 0;
    BOOL dRes;

    if (!A || !B || !P || !Res)
	return FALSE;

    Res_len = (uint32_t *)malloc((n + 1) * sizeof(uint32_t));
    if (!Res_len)
	return FALSE;

    dRes = Add(Res_len, A, B, len, &Carry);

    Res_len[n] = Carry;

    dRes &= nt_div32(NULL, NULL, Res, Res_len, P, n * 2, (n + 1) * 2, n * 2);

    free(Res_len);
    return dRes;
}


void nmul(pCP_CALL_CTX pCallCtx, uint32_t *a, uint32_t *b, uint32_t *c, int Nb, int Nc)
{
    uint32_t *Curr = NULL;
    uint32_t len_b = Nb * sizeof(uint32_t) / 2, len_a = (Nb + Nc) * sizeof(uint32_t) / 2;
    int i;

    UNUSED(pCallCtx);

    if (!a || !b || !c)
	return;

    memset(a, 0, len_a);

    Curr = (uint32_t*)malloc(len_a * 2);
    if (!Curr)
	return;

    for (i = 0; i < Nc / 2; i++)
    {
	memset(Curr, 0, len_a);
	Mult(Curr + i, b, c[i], len_b);
	Add(a, a, Curr, len_a, NULL);
    }

    free(Curr);
}


uint32_t mmul(pCP_CALL_CTX pCallCtx, uint32_t *A, uint32_t *B, uint32_t *C, uint32_t *P, int N)
{
    uint32_t *Curr = NULL;
    BOOL dRes = TRUE;

    if (!A || !B || !C || !P)
	return FALSE;

    Curr = (uint32_t*)malloc(2 * N * sizeof(uint32_t) / 2);
    if (!Curr)
	return FALSE;

    nmul(pCallCtx, Curr, B, C, N, N);

    dRes = nt_div32(pCallCtx, NULL, A, Curr, P, N, 2 * N, N);

    free(Curr);

    return dRes;
}

BOOL MultModP_DW_Common(pCP_CALL_CTX pCallCtx, uint64_t * Res, uint64_t * A, uint32_t B, uint64_t * P, uint32_t dwModLen)
{
    uint64_t *Buf_qw = NULL;
    uint32_t Qw_len = dwModLen / sizeof(uint64_t);
    BOOL dRes;

    if (!A || !P || !Res)
	return FALSE;

    if (!B)
    {
	memset(Res, 0, dwModLen);
	return TRUE;
    }

    Buf_qw = (uint64_t*)malloc(sizeof(uint64_t) * (Qw_len + 1));
    if (!Buf_qw)
	return FALSE;

    dRes = Mult_64(Buf_qw, A, B, dwModLen);

    dRes &= ndiv64(pCallCtx, NULL, Res, Buf_qw, P, Qw_len, Qw_len + 1, Qw_len);

    free(Buf_qw);
    return dRes;
}

BOOL MultModP_Common(pCP_CALL_CTX pCallCtx, uint64_t * Res, uint64_t * A, uint64_t *B, uint64_t * P, uint32_t dwModLen)
{
    uint32_t *A_dw = NULL, *P_dw = NULL, *B_dw = NULL, *Res_dw = NULL;
    uint32_t Qw_len = dwModLen / sizeof(uint64_t);
    uint32_t Dw_len = dwModLen / sizeof(uint32_t);
    BOOL dRes;

    if (!A || !B || !P || !Res)
	return FALSE;

    Res_dw = (uint32_t*)malloc(4 * dwModLen);
    if (!Res_dw)
	return FALSE;

    A_dw = Res_dw + Dw_len;
    B_dw = A_dw + Dw_len;
    P_dw = B_dw + Dw_len;

    dwtoqw_buf(A_dw, A, Qw_len);
    dwtoqw_buf(B_dw, B, Qw_len);
    dwtoqw_buf(P_dw, P, Qw_len);

    dRes = mmul(pCallCtx, Res_dw, A_dw, B_dw, P_dw, 2 * Dw_len);

    qwtodw_buf(Res, Res_dw, Dw_len);

    free(Res_dw);
    return dRes;
}

