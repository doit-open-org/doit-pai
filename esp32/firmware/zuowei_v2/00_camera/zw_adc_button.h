#include "button.h"

class ZwAdcButton : public Button {
public:
    ZwAdcButton(const button_adc_config_t& adc_config);
};