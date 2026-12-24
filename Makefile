.PHONY: all clean translator simulator

all:
	$(MAKE) -C translator
	$(MAKE) -C simulator

translator:
	$(MAKE) -C translator

simulator:
	$(MAKE) -C simulator

clean:
	$(MAKE) -C translator clean
	$(MAKE) -C simulator clean

rave:
	$(MAKE) -C rave-ext all
