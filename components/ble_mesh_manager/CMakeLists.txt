idf_component_register( SRCS 
                            "oxii_ble_mesh_manager.c"
                            "tid_control/oxii_tid_control.c"
                            "tid_system/oxii_tid_system.c"
                        INCLUDE_DIRS 
                            "include"
                            "tid_control"
                            "tid_system"
                        REQUIRES 
                            bt 
                            database
                      ) 