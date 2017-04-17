SUBDIRS=shared model loop

all:
	@for SUBDIR in $(SUBDIRS); do (make -C $$SUBDIR $@); done

clean:
	@for SUBDIR in $(SUBDIRS); do (make -C $$SUBDIR $@); done
