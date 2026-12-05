int executeVcsMasterCommand(StorylandMissionVm& vm, uint16_t command, std::string& error) {
    if (!vm.vcs) {
        return 0;
    }
    const auto& master = storylandVcsOpcodeMaster(vm.vcsOpcodePlatform);
    const auto* native = master.entry(command);
    if (!native) {
        error = std::string(master.name) + " does not contain this command.";
        return -1;
    }
    if (native->dispatch == StorylandVcsOpcodeDispatch::Missing) {
        error = std::string(master.name) + " rejects this unused command slot.";
        return -1;
    }
    if (native->dispatch == StorylandVcsOpcodeDispatch::NoOperation) {
        return 1;
    }
    const int count = storylandVcsInertOperandCount(command);
    if (count >= 0) {
        for (int index = 0; index < count; ++index) {
            Operand value;
            if (!readOperand(vm, value)) {
                error = "The command ends before all its values have been read.";
                return -1;
            }
        }
        return 1;
    }
    if (vm.vcsOpcodePlatform == StorylandVcsOpcodePlatform::Psp &&
        (command == 0x03C9 || command == 0x03CD)) {
        error = "This PSP state query has no implementation in Storyland yet.";
        return -1;
    }
    return 0;
}
