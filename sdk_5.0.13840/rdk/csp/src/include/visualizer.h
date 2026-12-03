#ifndef _CP_VISUZALIZER_
#define _CP_VISUZALIZER_

/*! \ingroup hvis_type 
 * \brief ƒокумент, дл€ которого спрашиваетс€ разрешение на подпись. 
 */
typedef DATA_BLOB HS_SIGNING_DATA, *PHS_SIGNING_DATA;

/*! \ingroup hvis_type 
 * \brief —писок документов, которые включены в подписываемый документ. 
 */
typedef struct {
    DWORD number; //!< число документов в структуре.
    HS_SIGNING_DATA documents[1]; //!< массив документов измен€емой длины.
} HS_ADDITIONAL_DATA, *PHS_ADDITIONAL_DATA;

#endif /*_CP_VISUZALIZER_*/
