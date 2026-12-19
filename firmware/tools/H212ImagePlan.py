"""Pure sector plan for replacing the exact previously accepted H29 image."""
from H29ImagePlan import ImagePlan, OtaState, APP_START, META_START, META_END, FLASH, require

APP_END = 0x62E000


class UpgradePlan:
    def __init__(self, h1, h29_app, h29_live, expression_app):
        previous = ImagePlan(h1, h29_app)
        require(previous.app_end == APP_END, "Unexpected H29 sector extent")
        require(h29_live == previous.image(OtaState.VALID),
                "H29 is not the exact accepted VALID image; STOP without writes")
        candidate = ImagePlan(h29_live, expression_app)
        require(candidate.app_end == APP_END, "Unexpected H212 sector extent")
        self.previous = h29_live
        self.candidate = candidate

    def image(self, state):
        return self.candidate.image(state)

    def verify_live(self, live):
        require(live == self.previous, "Live flash differs from reviewed accepted H29; STOP")
        return live

    def recovery(self, live):
        require(len(live) == FLASH, "Unexpected flash length")
        for start, end in ((0, META_START), (META_END, APP_START), (APP_END, FLASH)):
            require(live[start:end] == self.previous[start:end], "Protected bytes changed; STOP")
        # No reset/boot can be requested until the full restored image matches.
        return self.previous[APP_START:APP_END], self.previous[META_START:META_END], self.previous
