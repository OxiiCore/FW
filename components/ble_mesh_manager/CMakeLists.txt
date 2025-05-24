idf_component_register( SRCS 
                            "oxii_ble_mesh_manager.c"
                            "device_control/oxii_mesh_data_control.c"
                        INCLUDE_DIRS 
                            "include"
                            "device_control"
                        REQUIRES 
                            bt 
                            database
                      ) 