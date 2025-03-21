#ifndef _AUDIO_H_
#define _AUDIO_H_

#include "door.h"


#define ADD_USERS                                0 //Dang_ky_nguoi_dung
#define DELETE_USERS                             2 //Xoa_nguoi_dung
#define SYSTEM_SETTINGS                          4 //Cai_dat_he_thong
#define NETWORK_SETTINGS                         6 //Cai_dat_mang
#define ADD_FINGERPRINTS                         8 //Them_van_tay
#define ADD_PIN_CODES                            10 //Them_mat_khau
#define ADD_KEY_CARDS                            12 //Them_the_cam_ung
#define ADD_A_ONE_TIME_PIN_CODE                  14 //Them_mat_khau_dung_mot_lan
#define DELETE_A_FINGERPRINT                     16 //Xoa_mot_van_tay
#define DELETE_A_PIN_CODE                        18 //Xoa_mot_mat_khau
#define DELETE_A_KEY_CARD                        20 //Xoa_mot_the_cam_ung
#define DELETE_ALL_FINGERPRINTS                  22 //Xoa_tat_ca_van_tay
#define DELETE_ALL_PIN_CODES                     24 //Xoa_tat_ca_mat_khau
#define DELETE_ALL_KEY_CARDS                     26 //Xoa_tat_ca_the_cam_ung
#define DELETE_THE_ONE_TIME_PIN_CODE             28 //Xoa_mat_khau_dung_mot_lan
#define VOLUME_SETTINGS                          30 //Dieu_chinh_am_luong
#define SAFE_MODE_SETTINGS                       32 //Cai_dat_che_do_an_toan
#define LANGUAGE_SETTINGS                        34 //Cai_dat_ngon_ngu
#define RESET_FACTORY_SETTINGS                   36 //Khoi_phuc_cai_dat_goc
#define CONNECT_TO_THE_BLUETOOTH_NETWORK         38 //Chon_mang_Bluetooth
#define CONNECT_TO_THE_ZIGBEE_NETWORK            40 //Chon_mang_Zigbee
#define USER                                     42 //Nguoi_dung
#define ADMINISTRATOR                            44 //Nguoi_quan_ly
#define PLACE_FINGERPRINT_IN_DIFFERENT_ANGLES    46 //Ban_hay_dat_van_tay_tai_cac_goc_khac_nhau
#define CHANGE_PLACING_ANGLE_OF_FINGERPRINT      48 //Doi_goc_dat_van_tay
#define THE_FINGERPRINT_HAS_BEEN_ALREADY_USED    50 //Van_tay_nay_da_duoc_su_dung
#define OUT_OF_STORAGE_FOR_NEW_FINGERPRINTS      52 //Van_tay_da_day
#define PLEASE_ENTER_A_NEW_PIN_CODE              54 //Ban_hay_nhap_mat_khau_moi
#define PLEASE_RE_ENTER_THE_PIN_CODE             56 //Ban_hay_nhap_lai_mat_khau_moi
#define THE_PIN_CODE_HAS_ALREADY_BEEN_USED       58 //Mat_khau_nay_da_duoc_su_dung
#define OUT_OF_STORAGE_FOR_NEW_PIN_CODES         60 //Mat_khau_da_day
#define PLEASE_SWIPE_THE_KEY_CARD                62 //Ban_hay_quet_the_cam_ung
#define THE_KEY_CARD_HAS_ALREADY_BEEN_USED       64 //The_cam_ung_nay_da_duoc_su_dung
#define OUT_OF_STORAGE_FOR_NEW_KEY_CARDS         66 //The_cam_ung_da_day
#define PLEASE_ENTER_A_ONE_TIME_PIN_CODE         68 //Ban_hay_nhap_mat_khau_dung_mot_lan
#define PLEASE_RE_ENTER_THE_ONE_TIME_PIN_CODE    70 //Ban_hay_nhap_lai_mat_khau_dung_mot_lan
#define THE_ONE_TIME_PIN_CODE_ALREADY_BEEN_USED  72 //Da_ton_tai_mat_khau_dung_mot_lan
#define DELETE_OR_USE_ONE_TIME_PIN_CODE		     74 //Ban_phai_xoa_hoac_dung_truoc_khi_tao_moi
#define PLEASE_ENTER_ORDER_NUMBER_WANT_DELETE 	 76 //Ban_hay_nhap_so_thu_tu_muon_xoa
#define THE_USER_DOES_NOT_EXIST                  78 //Nguoi_dung_khong_ton_tai
#define PRESS_HASH_TO_CONFIRM                    80 //De_xac_nhan_bam_phim_thang
#define PRESS_ASTERISK_TO_RETURN                 82 //De_quay_lai_bam_phim_sao
#define PLEASE_LOG_IN_AS_THE_ADMINISTRATOR       84 //Ban_hay_nhap_tai_khoan_nguoi_quan_ly
#define SUCCESSFULLY_OPERATED                    86 //Thao_tac_thanh_cong
#define FAILED_TO_OPERATE                        88 //Thao_tac_khong_thanh_cong
#define SUCCESSFULLY_VERIFIED                    90 //Xac_minh_thanh_cong
#define FAILED_TO_VERIFY                         92 //Xac_minh_khong_thanh_cong
#define VOLUME_HIGH                              94 //Am_luong_lon
#define VOLUME_NORMAL                            96 //Am_luong_vua
#define VOLUME_LOW                               98 //Am_luong_nho
#define SILENT_MODE_ON                           100 //Che_do_im_lang
#define INSIDE_LOCK_MODE_SETTINGS                102 //Cai_dat_khoa_trai
#define AUTO_RE_LOCK_MODE_SETTINGS               104 //Cai_dat_thuong_mo
#define ENABLE_INSIDE_LOCK_MODE                  106 //Kich_hoat_khoa_trai
#define DISABLE_INSIDE_LOCK_MODE                 108 //Huy_khoa_trai
#define ENABLE_AUTO_RE_LOCK_MODE                 110 //Kich_hoat_thuong_mo
#define DISABLE_AUTO_RE_LOCK_MODE                112 //Huy_thuong_mo
#define THE_INSIDE_LOCK_MODE_HAS_BEEN_ENABLED    114 //Da_kich_hoat_khoa_trai
#define THE_INSIDE_LOCK_MODE_HAS_BEEN_DISABLED   116 //Da_huy_khoa_trai
#define THE_AUTO_RE_LOCK_MODE_HAS_BEEN_ENABLED   118 //Da_kich_hoat_thuong_mo
#define THE_AUTO_RE_LOCK_MODE_HAS_BEEN_DISABLE   120 //Da_huy_thuong_mo
#define VIETNAMESE_S                             122 //Tieng_Viet
#define ENGLISH_S                                124 //Tieng_Anh
#define RESET_TO_FACTORY_SETTINGS_SUCCESSFULLY   126 //Khoi_phuc_cai_dat_goc_thanh_cong
#define FAIL_TO_RESET_TO_THE_FACTORY_SETTINGS    128 //Khoi_phuc_cai_dat_goc_khong_thanh_cong
#define CONNECTING_TO_THE_NETWORK                130 //Gia_nhap_mang
#define DISCONNECTING_FROM_THE_NETWORK           132 //Roi_mang
//#define THE_INSIDE_LOCK_MODE_HAS_BEEN_ENABLED    134 //Da_chuyen_sang_trang_thai_khoa_trai
//#define THE_AUTO_RE_LOCK_MODE_HAS_BEEN_ENABLED   136 //Da_chuyen_sang_trang_thai_thuong_mo
#define PRESS_HASH_TO_GO_TO_SETTINGS             138 //Bam_phim_thang_de_vao_danh_sach_cai_dat
#define PLEASE_SET_UP_THE_ADMINISTRATOR          140 //De_nghi_cai_dat_nguoi_quan_ly
#define ENTER_SYSTEM_ERRORS_CHECKING_MODE        142 //Da_vao_che_do_kiem_tra_loi_he_thong
#define SYSTEM_ERRORS_NOT_FOUND                  144 //Khong_co_loi_he_thong
#define A_SYSTEM_ERROR_HAS_OCCURRED_             146 //Canh_bao_loi_he_thong
#define SYNTAX_ERROR                             148 //Loi_so
#define THE_DEVICE_IS_READY                      150 //Thiet_bi_da_san_sang
#define PRESS                                    152 //Bam_phim
#define ZERO                                     154 //Khong
#define ONE                                      156 //Mot
#define TWO                                      158 //Hai
#define THREE                                    160 //Ba
#define FOUR                                     162 //Bon
#define FIVE                                     164 //Nam
#define SIX                                      166 //Sau
#define SEVEN                                    168 //Bay
#define EIGHT                                    170 //Tam
#define NINE                                     172 //Chin
#define ASTERISK                                 174 //Sao
#define HASH_S                                   176 //Thang
#define THE_DOOR_HAS_BEEN_LOCKED_FROM_INSIDE     178 //Ben_trong_cua_da_khoa_trai
#define THE_LOCK_IS_READY                        180 //Khoa_da_san_sang
#define ENTERED_SEFT_PROTECT_MODE                182 //Da_vao_che_do_tu_bao_ve
#define SYSTEM_ERRORS_CHECKING_MODE              184 //Che do kiem tra loi he thong
#define LISTEN_AGAIN_PRESS_HASH                  186 //De_nghe_lai_bam_thang
#define HELLO_I_AM_SMART_LOCK_LUVIT              188 //Xin_chao_toi_la_khoa_thong_minh_Luvit
#define I_AM_INITIALIZING_PLEASE_WAIT            190 //Toi_dang_khoi_tao_xin_vui_long_doi
#define I_AM_READY_TO_SERVE                      192 //Toi_da_san_sang_phuc_vu
#define THANK_YOU                                194 //Xin_cam_on
#define NUMBER_OF_CURRENT_USERS_IS_EMPTY         196 //So_nguoi_su_dung_trong
#define PLEASE_PLACE_YOUR_FINGERPRINT_AGAIN      198 //Moi_dat_lai_van_tay
#define SEARCHING_FOR_NETWORK                    200 //Dang_tim_mang
#define NETWORK_FOUND                            202 //Da_tim_thay_mang
#define NETWORK_DISCONNECTED_SUCCESSFULLY        204 //Roi_mang_thanh_cong
#define CANNOT_FIND_THE_NETWORK                  206 //Khong_tim_thay_mang
#define PLEASE_TRY_AGAIN                         208 //Xin_vui_long_thu_lai
#define WAKE_UP_KEYPAD                           210 //Am_thanh_vuot_ban_phim
#define PRESS_KEY                                211 //Am_thanh_bam_phim
#define SWITCH                                   212 //Am_thanh_chuyen_mach
#define WARNING                                  213 //Am_thanh_canh_cao
#define BELL                                     214 //Am_thanh_chuong
#define LOW_BATTERY                              215 //Canh bao pin yeu


#define HIGHT_SOUND         231
#define NORMAL_SOUND        228
#define LOW_SOUND           226
#define NOT_SOUND           224 
#define STOP_SOUND          0xFE
#define LOOP_PLAY           0xF2

#define LENGTH_TIME         120


enum
{
    KEYPAD_EVENT = 1,
    FP_EVENT = 2,
    CARD_EVENT = 3,
    ZB_EVENT = 4,
    BELL_EVENT = 5,
    LOCKLEFT_EVENT = 6,
    ALL_EVENTS = 7,
    KP_FP_CARD_EVENT = 8,
    NO_EVENT = 9
};

enum
{
    AudioPinCode = 1,
    AudioFingerPrint = 2,
    AudioCard     = 3,
    AudioApp      = 4
};


void AUDIO_Init(void);
void WT588D_Init();
void CS_set();
void CS_reset();
void AUDIO_Play(uint8_t Address);

uint8_t AUDIO_Busy(void);

void AUDIO_Play_Wait(uint8_t Address);

void AUDIO_Play_Wait_Fp(uint8_t Address);

void AUDIO_Play_Wait_TimeOut(uint8_t Address, uint8_t Language);

void AUDIO_Play_TimeOut(uint8_t Address, uint8_t Language);

void AUDIO_Play_Wait_TimeOut_NoEven(uint8_t Address, uint8_t Language);

void AUDIO_Play_When_Press(uint8_t Address, uint8_t* Str);

void AUDIO_Play_When_Press_Btn(uint8_t Address, uint8_t* Str);

void AUDIO_Play_Without_Wait(uint8_t Address);

uint8_t AUDIO_Play_Multi_File(uint8_t* buff, uint8_t len,\
                         uint8_t script, uint8_t language);

uint8_t AUDIO_Play_One_File(uint8_t file, uint8_t script,\
                         uint8_t language);

uint8_t AUDIO_Play_HardwareTestScriptAndReset(void);

uint8_t AUDIO_Play_InitScript(void);

uint8_t AUDIO_Play_ScriptHasNoDataInMemory(void);

uint8_t AUDIO_Play_UserAddScript(void);

uint8_t AUDIO_Play_SettingScript(void);

uint8_t AUDIO_Play_ManagerAddScript(uint8_t Source);

uint8_t AUDIO_Play_ManagerUserAddScript(void);

uint8_t AUDIO_Play_ManagerReAddScript(uint8_t Source);

uint8_t AUDIO_Play_ManagerScript(void);

uint8_t AUDIO_Play_UserScript(void);

uint8_t AUDIO_Play_ScriptSelectManagerOrUser(void);

uint8_t AUDIO_Play_IdNotificationScript(void);

uint8_t AUDIO_Play_PasswordDeleteScript(void);

uint8_t AUDIO_Play_NumberOfCurrentUsersIsEmptyScript(void);

uint8_t AUDIO_Play_EnterUserSequenceNumber(void);

uint8_t AUDIO_Play_SystemSettingScript(void);

uint8_t AUDIO_Play_VolumeSettingScript(void);

uint8_t AUDIO_Play_LanguageSettingScript(void);

uint8_t AUDIO_Play_SafeModeSettingScript(void);

uint8_t AUDIO_Play_LockLeftModeSettingScript(void);

uint8_t AUDIO_Play_AutoReLockModeSettingScript(void);

uint8_t AUDIO_Play_NetworkSettingScript(void);

uint8_t AUDIO_Play_BleZbNetworkSettingScript(void);

uint8_t AUDIO_Play_FactoryResetScript(void);

uint8_t AUDIO_Play_AdminAddScript(void);

#endif /* _AUDIO_H_*/