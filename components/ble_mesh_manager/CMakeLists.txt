idf_component_register( SRCS 
                            "oxii_ble_mesh_manager.c"
                            "tid_control/oxii_tid_control.c"
                            "tid_system/oxii_tid_system.c"
                            "tid_mesh/oxii_tid_mesh.c"
                        INCLUDE_DIRS 
                            "include"
                            "tid_control"
                            "tid_system"
                            "tid_mesh"
                        REQUIRES 
                            bt 
                            oxii_common
                            database
                            ble_manager
                      ) 