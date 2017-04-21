SUBDIRS=shared model communication loop

all:
	@for SUBDIR in $(SUBDIRS); do (make -C $$SUBDIR $@); done

test:
	@for t in bin/*_test; do echo START $$t $(TESTARG); $$t $(TESTARG); done

clean:
	@for SUBDIR in $(SUBDIRS); do (make -C $$SUBDIR $@); done
