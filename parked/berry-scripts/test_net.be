import global
print("NET connected=", global.berry_itoa(global.berry_net_connected()), " ip=", global.berry_net_ip(), "\n")
print("WIFI quality=", global.berry_itoa(global.berry_wifi_quality()), "\n")
print("BAT=", global.berry_itoa(global.berry_power_percent()), "\n")
