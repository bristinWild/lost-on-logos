{
  description = "Lost on Logos - guess where in the world you are, on Logos Basecamp";

  inputs = {
    logos-module-builder.url = "github:logos-co/logos-module-builder/0.3.2";
    # The map distribution module (metadata.json "dependencies": osm).
    osm.url = "github:aegonmyy/logos-osm/6f7ac748f890c36a2de741c940ee5f6a392257eb";
    osm.inputs.logos-module-builder.follows = "logos-module-builder";
  };

  outputs = inputs@{ logos-module-builder, ... }:
    logos-module-builder.lib.mkLogosQmlModule {
      src = ./.;
      configFile = ./metadata.json;
      flakeInputs = inputs;
    };
}
