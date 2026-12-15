# Sauvegarde / chargement : scènes (.scene), projet (.angproj). Pas de Qt : le jeu s'en sert aussi.
av_module(Scene DEPS AngeVault::Core AngeVault::Physics2D AngeVault::Render2D nlohmann_json::nlohmann_json AngeVault::Ai AngeVault::Ui AngeVault::Audio)
