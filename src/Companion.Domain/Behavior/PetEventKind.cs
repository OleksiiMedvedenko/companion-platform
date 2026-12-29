namespace Companion.Domain.Behavior;

public enum PetEventKind
{
    HeadTouch = 1,
    DesktopLogin = 2,
    Mute = 3,
    Unmute = 4,
    Stop = 5,
    Resume = 6,
    IdleCheck = 7,
    LcdTap = 8,
    HeadTap = 9,
    // Reported by the robot, which knows how the petting felt.
    Petted = 10,
    Pestered = 11,
    // Hurtful words in a conversation.
    Hurt = 12
}
