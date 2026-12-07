#pragma once

#include "esphome/core/component.h"

namespace esphome
{
    namespace crow
    {

        class CrowComponent : public Component
        {
        public:
            void setup() override;
            void loop() override;
            void dump_config() override;

            float get_setup_priority() const override
            {
                return setup_priority::LATE;
            }
        };

    } // namespace crow
} // namespace esphome