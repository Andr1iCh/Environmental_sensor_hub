SENSOR_HUB_VERSION = 0.1.0
SENSOR_HUB_SITE = $(BR2_EXTERNAL_SENSORHUB_PATH)/package/sensor-hub/src
SENSOR_HUB_SITE_METHOD = local
SENSOR_HUB_DEPENDENCIES = libgpiod libarchive

define SENSOR_HUB_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) $(TARGET_CONFIGURE_OPTS) -C $(@D)
endef

define SENSOR_HUB_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/sensor-hub $(TARGET_DIR)/usr/bin/sensor-hub
	$(INSTALL) -D -m 0755 $(@D)/measurement-http $(TARGET_DIR)/var/www/sensor-hub/cgi-bin/measurements
endef

$(eval $(generic-package))
