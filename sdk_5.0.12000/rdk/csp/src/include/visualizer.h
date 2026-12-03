#ifndef _CP_VISUZALIZER_
#define _CP_VISUZALIZER_

/* Документ, для которого спрашивается разрешение на подпись */
typedef DATA_BLOB HS_SIGNING_DATA, *PHS_SIGNING_DATA;

/* Список документов, которые включены в подписываемый документ */
typedef struct {
    DWORD number;
    HS_SIGNING_DATA documents[1];
} HS_ADDITIONAL_DATA, *PHS_ADDITIONAL_DATA;

#endif /*_CP_VISUZALIZER_*/
